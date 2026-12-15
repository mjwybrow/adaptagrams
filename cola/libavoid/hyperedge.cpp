/*
 * vim: ts=4 sw=4 et tw=0 wm=0
 *
 * libavoid - Fast, Incremental, Object-avoiding Line Router
 *
 * Copyright (C) 2011-2014  Monash University
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later version.
 * See the file LICENSE.LGPL distributed with the library.
 *
 * Licensees holding a valid commercial license may use this file in
 * accordance with the commercial license agreement provided with the 
 * library.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  
 *
 * Author(s):  Michael Wybrow
*/

#include <functional>

#include "libavoid/hyperedge.h"
#include "libavoid/hyperedgetree.h"
#include "libavoid/mtst.h"
#include "libavoid/junction.h"
#include "libavoid/connector.h"
#include "libavoid/vertices.h"
#include "libavoid/connend.h"
#include "libavoid/shape.h"
#include "libavoid/router.h"
#include "libavoid/assertions.h"
#include "libavoid/debughandler.h"
#include "libavoid/debug.h"


namespace Avoid {

bool CmpVertInfByPosition::operator()(const VertInf *lhs,
        const VertInf *rhs) const
{
    if (lhs->point.x != rhs->point.x)
    {
        return lhs->point.x < rhs->point.x;
    }
    if (lhs->point.y != rhs->point.y)
    {
        return lhs->point.y < rhs->point.y;
    }
    if (lhs->uniqueId != rhs->uniqueId)
    {
        return lhs->uniqueId < rhs->uniqueId;
    }
    // Two vertices share an id only after the id counter wrapped (see the
    // header). Order them anyway, so that a set never merges them.
    return std::less<const VertInf *>()(lhs, rhs);
}

HyperedgeRerouter::HyperedgeRerouter()
    : m_router(nullptr)
{
}

void HyperedgeRerouter::setRouter(Router *router)
{
    m_router = router;
}

size_t HyperedgeRerouter::registerHyperedgeForRerouting(
        ConnEndList terminals)
{
    m_terminals_vector.push_back(terminals);
    m_root_junction_vector.push_back(nullptr);
    m_dropped_vector.push_back(false);

    return m_terminals_vector.size() - 1;
}

size_t HyperedgeRerouter::registerHyperedgeForRerouting(
        JunctionRef *junction)
{
    m_terminals_vector.push_back(ConnEndList());
    m_root_junction_vector.push_back(junction);
    m_dropped_vector.push_back(false);

    return m_terminals_vector.size() - 1;
}

// True if `obstacle` is a junction of the hyperedge that `root` belongs to, or
// a shape or junction that one of its connectors ends at.
bool HyperedgeRerouter::hyperedgeUses(JunctionRef *root,
        const Obstacle *obstacle)
{
    JunctionSet visited;
    std::vector<JunctionRef *> pending(1, root);
    while (!pending.empty())
    {
        JunctionRef *junction = pending.back();
        pending.pop_back();
        if (junction == obstacle)
        {
            return true;
        }
        if (!visited.insert(junction).second)
        {
            continue;
        }
        ConnRefList connectors = junction->attachedConnectors();
        for (ConnRefList::iterator curr = connectors.begin();
                curr != connectors.end(); ++curr)
        {
            std::pair<Obstacle *, Obstacle *> anchors =
                    (*curr)->endpointAnchors();
            for (Obstacle *anchor : {anchors.first, anchors.second})
            {
                if (anchor == obstacle)
                {
                    return true;
                }
                JunctionRef *next = dynamic_cast<JunctionRef *> (anchor);
                if (next)
                {
                    pending.push_back(next);
                }
            }
        }
    }
    return false;
}


// A shape or junction is being deleted.  The router frees it in the next
// processTransaction(), before calcHyperedgeConnectors() runs, so drop the
// registrations that would read it: those that have it as a terminal or as
// the root junction, and those whose hyperedge contains it or ends at it.
// A dropped registration keeps its index, so indexes returned by
// registerHyperedgeForRerouting() stay valid.  calcHyperedgeConnectors()
// warns about it and the hyperedge gets empty lists.
//
// This walks the hyperedge now, not in calcHyperedgeConnectors(), on purpose:
// objects deleted in this transaction are only freed at the start of the next
// processTransaction(), so the walk reads live objects, whereas at
// calcHyperedgeConnectors() time they would already be freed.  The cost is
// one walk per registered hyperedge per deletion.
void HyperedgeRerouter::objectDeleted(const Obstacle *obstacle)
{
    for (size_t i = 0; i < m_terminals_vector.size(); ++i)
    {
        bool uses = false;
        if (m_root_junction_vector[i])
        {
            uses = hyperedgeUses(m_root_junction_vector[i], obstacle);
        }
        for (ConnEndList::const_iterator it = m_terminals_vector[i].begin();
                !uses && it != m_terminals_vector[i].end(); ++it)
        {
            uses = (it->m_anchor_obj == obstacle);
        }
        if (uses)
        {
            m_root_junction_vector[i] = nullptr;
            m_terminals_vector[i].clear();
            m_dropped_vector[i] = true;
        }
    }
}


size_t HyperedgeRerouter::count(void) const
{
    return m_terminals_vector.size();
}

HyperedgeNewAndDeletedObjectLists HyperedgeRerouter::newAndDeletedObjectLists(
        size_t index) const
{
    HyperedgeNewAndDeletedObjectLists result;

    // The registrations are cleared once the transaction is processed, so
    // check the index against the results, not against count().  The four
    // result vectors always have the same size.
    const size_t reroutedCount = m_new_junctions_vector.size();
    COLA_ASSERT(index < reroutedCount);
    if (index >= reroutedCount)
    {
        err_printf("Warning: HyperedgeRerouter::newAndDeletedObjectLists(): "
                "index %d is out of range; the last transaction rerouted "
                "%d hyperedges.  Returning empty lists.\n",
                (int) index, (int) reroutedCount);
        return result;
    }

    result.newJunctionList = m_new_junctions_vector[index];
    result.deletedJunctionList = m_deleted_junctions_vector[index];
    result.newConnectorList = m_new_connectors_vector[index];
    result.deletedConnectorList = m_deleted_connectors_vector[index];

    return result;
}


void HyperedgeRerouter::clearNewAndDeletedObjectLists(void)
{
    m_new_junctions_vector.clear();
    m_deleted_junctions_vector.clear();
    m_new_connectors_vector.clear();
    m_deleted_connectors_vector.clear();
}


void HyperedgeRerouter::outputInstanceToSVG(FILE *fp)
{
    if (count() == 0)
    {
        return;
    }

    fprintf(fp, "    HyperedgeRerouter *hyperedgeRerouter = router->hyperedgeRerouter();\n");
    const size_t num_hyperedges = count();
    for (size_t i = 0; i < num_hyperedges; ++i)
    {
        if (m_root_junction_vector[i])
        {
            fprintf(fp, "    hyperedgeRerouter->registerHyperedgeForRerouting(junctionRef%u);\n",
                    m_root_junction_vector[i]->id());
        }
        else
        {
            fprintf(fp, "    ConnEndList heConnList%u;\n", (unsigned int) i);
            for (ConnEndList::const_iterator it = m_terminals_vector[i].begin();
                    it != m_terminals_vector[i].end(); ++it)
            {
                (*it).outputCode(fp, "heEnd");
                fprintf(fp, "    heConnList%u.push_back(heEndPt);\n",
                        (unsigned int) i);
            }
            fprintf(fp, "    hyperedgeRerouter->registerHyperedgeForRerouting(heConnList%u);\n",
                    (unsigned int) i);

        }
    }
    fprintf(fp, "\n");
}


// Follow connected junctions and connectors from the given connector to
// determine the hyperedge topology, saving objects to the deleted-objects
// vectors as we go.
bool HyperedgeRerouter::findAttachedObjects(size_t index,
        ConnRef *connector, JunctionRef *ignore, ConnRefSet& hyperedgeConns)
{
    bool validHyperedge = false;

    connector->assignConnectionPinVisibility(true);

    m_deleted_connectors_vector[index].push_back(connector);
    hyperedgeConns.insert(connector);

    std::pair<Obstacle *, Obstacle *> anchors = connector->endpointAnchors();
    JunctionRef *jFirst = dynamic_cast<JunctionRef *> (anchors.first);
    JunctionRef *jSecond = dynamic_cast<JunctionRef *> (anchors.second);

    if (jFirst)
    {
        // If attached to a junction and not one we've explored, then continue.
        if (jFirst != ignore)
        {
            validHyperedge |= findAttachedObjects(index, jFirst, connector, hyperedgeConns);
        }
    }
    else
    {
        // If its an endpoint, then record the vertex for this endpoint.
        COLA_ASSERT(connector->m_src_vert);
        m_terminal_vertices_vector[index].insert(connector->m_src_vert);
    }

    if (jSecond)
    {
        // If attached to a junction and not one we've explored, then continue.
        if (jSecond != ignore)
        {
            validHyperedge |= findAttachedObjects(index, jSecond, connector, hyperedgeConns);
        }
    }
    else
    {
        // If its an endpoint, then record the vertex for this endpoint.
        COLA_ASSERT(connector->m_dst_vert);
        m_terminal_vertices_vector[index].insert(connector->m_dst_vert);
    }
    return validHyperedge;
}


// Follow connected junctions and connectors from the given junction to
// determine the hyperedge topology, saving objects to the deleted-objects
// vectors as we go.
bool HyperedgeRerouter::findAttachedObjects(size_t index,
        JunctionRef *junction, ConnRef *ignore, ConnRefSet& hyperedgeConns)
{
    bool validHyperedge = false;

    m_deleted_junctions_vector[index].push_back(junction);

    ConnRefList connectors = junction->attachedConnectors();

    if (connectors.size() > 2)
    {
        // A valid hyperedge must have at least one junction with three
        // connectors attached, i.e., more than two endpoints.
        validHyperedge |= true;
    }

    for (ConnRefList::iterator curr  = connectors.begin();
            curr != connectors.end(); ++curr)
    {
        if (*curr == ignore)
        {
            continue;
        }

        COLA_ASSERT(*curr != nullptr);
        validHyperedge |= findAttachedObjects(index, (*curr), junction, hyperedgeConns);
    }
    return validHyperedge;
}


// Populate the deleted-object vectors with all the connectors and junctions
// that form the registered hyperedges.  Then return the set of all these
// connectors so they can be ignored for individual rerouting.
//
// A registration that can't be rerouted gets empty lists, performRerouting()
// skips it, and its connectors are left to be rerouted as normal connectors:
// they are not in the returned set, and any pin visibility that
// findAttachedObjects() assigned to them is undone.
ConnRefSet HyperedgeRerouter::calcHyperedgeConnectors(void)
{
    COLA_ASSERT(m_router != nullptr);

    ConnRefSet allRegisteredHyperedgeConns;
    // Junctions of the hyperedges that will be rerouted, to find a hyperedge
    // that is registered more than once.
    JunctionSet reroutedJunctions;

    // Clear the deleted-object vectors.  We populate them here if necessary.
    m_deleted_junctions_vector.clear();
    m_deleted_junctions_vector.resize(count());
    m_deleted_connectors_vector.clear();
    m_deleted_connectors_vector.resize(count());

    m_terminal_vertices_vector.clear();
    m_terminal_vertices_vector.resize(count());
    m_terminal_connends_vector.clear();
    m_terminal_connends_vector.resize(count());
    m_added_vertices.clear();

    // Populate the deleted-object vectors.
    const size_t num_hyperedges = count();
    for (size_t i = 0; i < num_hyperedges; ++i)
    {
        if (m_dropped_vector[i])
        {
            err_printf("Warning: Hyperedge %d registered with "
                       "HyperedgeRerouter uses a shape or junction that was "
                       "deleted before the transaction was processed and will "
                       "be ignored.\n", (int) i);
            continue;
        }

        if (m_root_junction_vector[i])
        {
            if (reroutedJunctions.count(m_root_junction_vector[i]) > 0)
            {
                // An earlier registration already reroutes this hyperedge.
                // Rerouting it again would use the vertices of connectors
                // that the first rerouting deletes.
                err_printf("Warning: Hyperedge %d registered with "
                           "HyperedgeRerouter is already registered for "
                           "rerouting in this transaction and will be "
                           "ignored.\n", (int) i);
                continue;
            }

            // Follow objects attached to junction to find the hyperedge.
            // Keep its connectors apart until we know it is valid.
            ConnRefSet hyperedgeConns;
            bool valid = findAttachedObjects(i, m_root_junction_vector[i], nullptr,
                    hyperedgeConns);
            if (valid)
            {
                allRegisteredHyperedgeConns.insert(hyperedgeConns.begin(),
                        hyperedgeConns.end());
                reroutedJunctions.insert(m_deleted_junctions_vector[i].begin(),
                        m_deleted_junctions_vector[i].end());
            }
            else
            {
                err_printf("Warning: Hyperedge %d registered with "
                           "HyperedgeRerouter is invalid and will be "
                           "ignored.\n", (int) i);
                // Hyperedge is invalid.  Clear the terminals and other info
                // so it will be ignored, and rerouted as a normal set of 
                // connectors.
                for (ConnRefSet::iterator it = hyperedgeConns.begin();
                        it != hyperedgeConns.end(); ++it)
                {
                    (*it)->assignConnectionPinVisibility(false);
                }
                m_terminals_vector[i].clear();
                m_terminal_vertices_vector[i].clear();
                m_deleted_junctions_vector[i].clear();
                m_deleted_connectors_vector[i].clear();
            }
            continue;
        }

        // Alternatively, we have a set of ConnEnds, so store the
        // corresponding terminals
        bool valid = true;
        for (ConnEndList::const_iterator it = m_terminals_vector[i].begin();
                it != m_terminals_vector[i].end(); ++it)
        {
            std::pair<bool, VertInf *> maybeNewVertex =
                    it->getHyperedgeVertex(m_router);
            if (maybeNewVertex.second == nullptr)
            {
                // The shape has no pin of this class.  That is a caller
                // error.  It is never because an exclusive pin is in use:
                // Router::rerouteAndCallbackConnectors() frees all active
                // pins before calling calcHyperedgeConnectors().
                COLA_ASSERT(maybeNewVertex.second != nullptr);
                err_printf("Warning: Hyperedge %d registered with "
                           "HyperedgeRerouter has a terminal on a shape with "
                           "no usable connection pin of class %u and will be "
                           "ignored.\n", (int) i,
                           it->m_connection_pin_class_id);
                valid = false;
                break;
            }
            m_terminal_vertices_vector[i].insert(maybeNewVertex.second);
            // Remember the ConnEnd, to attach the new connectors to it.
            m_terminal_connends_vector[i].insert(
                    std::make_pair(maybeNewVertex.second, *it));

            if (maybeNewVertex.first)
            {
                // This is a newly created vertex.  Remember it so we can
                // free it and it's visibility edges later.
                m_added_vertices.push_back(maybeNewVertex.second);
            }
        }
        if (valid && m_terminal_vertices_vector[i].size() < 3)
        {
            // As for a junction, a hyperedge needs more than two endpoints.
            err_printf("Warning: Hyperedge %d registered with "
                       "HyperedgeRerouter is invalid and will be "
                       "ignored.\n", (int) i);
            valid = false;
        }
        if (!valid)
        {
            m_terminal_vertices_vector[i].clear();
            m_terminal_connends_vector[i].clear();
        }
    }

    // Return these connectors that don't require rerouting.
    return allRegisteredHyperedgeConns;
}


void HyperedgeRerouter::performRerouting(void)
{
    COLA_ASSERT(m_router != nullptr);

    m_new_junctions_vector.clear();
    m_new_junctions_vector.resize(count());
    m_new_connectors_vector.clear();
    m_new_connectors_vector.resize(count());

#ifdef DEBUGHANDLER
    if (m_router->debugHandler())
    {
        std::vector<Box> obstacleBoxes;
        ObstacleList::iterator obstacleIt = m_router->m_obstacles.begin();
        while (obstacleIt != m_router->m_obstacles.end())
        {
            Obstacle *obstacle = *obstacleIt;
            JunctionRef *junction = dynamic_cast<JunctionRef *> (obstacle);
            if (junction && ! junction->positionFixed())
            {
                // Junctions that are free to move are not treated as obstacles.
                ++obstacleIt;
                continue;
            }
            Box bbox = obstacle->routingBox();
            obstacleBoxes.push_back(bbox);
            ++obstacleIt;
        }
        m_router->debugHandler()->updateObstacleBoxes(obstacleBoxes);
    }
#endif

    // For each hyperedge...
    const size_t num_hyperedges = count();
    for (size_t i = 0; i < num_hyperedges; ++i)
    {
        if (m_terminal_vertices_vector[i].empty())
        {
            // Invalid hyperedge, ignore.
            continue;
        }

        // Execute the MTST method to find good junction positions and an
        // initial path.  A hyperedge tree will be built for the new route.
        JunctionHyperedgeTreeNodeMap hyperedgeTreeJunctions;
        MinimumTerminalSpanningTree mtst(m_router, 
                m_terminal_vertices_vector[i], &hyperedgeTreeJunctions);

        // The older MTST construction method (faster, worse results).
        //mtst.constructSequential();
        
        // The preferred MTST construction method.
        // Slightly slower, better quality results.
        mtst.constructInterleaved();

        HyperedgeTreeNode *treeRoot = mtst.rootJunction();
        COLA_ASSERT(treeRoot);
        
        // Fill in connector information and join them to junctions of endpoints
        // of original connectors.
        treeRoot->addConns(nullptr, m_router, 
                m_deleted_connectors_vector[i], m_terminal_connends_vector[i],
                nullptr);

        // Output the list of new junctions and connectors from hyperedge tree.
        treeRoot->listJunctionsAndConnectors(nullptr, m_new_junctions_vector[i],
                m_new_connectors_vector[i]);

        // Write paths from the hyperedge tree back into individual
        // connector routes.
        for (size_t pass = 0; pass < 2; ++pass)
        {
            treeRoot->writeEdgesToConns(nullptr, pass);
        }

        // Tell the router that we are deleting the objects used for the
        // previous path for the hyperedge.
        for (ConnRefList::iterator curr = 
                m_deleted_connectors_vector[i].begin();
                curr != m_deleted_connectors_vector[i].end(); ++curr)
        {
            // Clear visibility assigned for connection pins.
            (*curr)->assignConnectionPinVisibility(false);

            m_router->deleteConnector(*curr);
        }
        for (JunctionRefList::iterator curr = 
                m_deleted_junctions_vector[i].begin();
                curr != m_deleted_junctions_vector[i].end(); ++curr)
        {
            m_router->deleteJunction(*curr);
        }
    }

    // Clear the input to this class, so that new objects can be registered
    // for rerouting for the next time that transaction that is processed.
    m_terminals_vector.clear();
    m_root_junction_vector.clear();
    m_dropped_vector.clear();

    // Free temporarily added vertices.
    for (VertexList::iterator curr = m_added_vertices.begin();
            curr != m_added_vertices.end(); ++curr)
    {
        (*curr)->removeFromGraph();
        m_router->vertices.removeVertex(*curr);
        delete *curr;
    }
    m_added_vertices.clear();
}


}
    
