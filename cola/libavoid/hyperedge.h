/*
 * vim: ts=4 sw=4 et tw=0 wm=0
 *
 * libavoid - Fast, Incremental, Object-avoiding Line Router
 *
 * Copyright (C) 2011-2015  Monash University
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
 * Author(s):   Michael Wybrow
*/

//! @file    hyperedge.h
//! @brief   Contains the interface for the HyperedgeRerouter class.

#ifndef AVOID_HYPEREDGE_H
#define AVOID_HYPEREDGE_H

#include <cstdio>
#include <list>
#include <map>
#include <vector>
#include <set>

#include "libavoid/dllexport.h"
#include "libavoid/connend.h"

namespace Avoid {

class ConnRef;
class JunctionRef;
class Obstacle;
class Router;
class ConnEnd;
class VertInf;

//! @brief   A list of ConnEnd objects.
typedef std::list<ConnEnd> ConnEndList;

//! @brief   A list of ConnRef objects.
typedef std::list<ConnRef *> ConnRefList;

//! @brief   A list of JunctionRef objects.
typedef std::list<JunctionRef *> JunctionRefList;

typedef std::list<VertInf *> VertexList;
typedef std::set<ConnRef *> ConnRefSet;

// Orders vertices by position (x, then y), then by creation order
// (VertInf::uniqueId), never by address. The terminal sets of hyperedge
// rerouting use it: MinimumTerminalSpanningTree seeds its search with the
// terminals in this order, which decides between equally short trees.
// Ordered by address, the tree depended on heap layout and on the order in
// which shapes were created (https://github.com/Aksem/adaptagrams/issues/48).
//
// Why position first, and not creation order alone: creation order is
// history, not layout. The same diagram built in another order would get
// another tree, and the terminals of a hyperedge registered through a
// junction are the ends of connectors that the previous rerouting created,
// in the order it walked the previous tree.
//
// Why a tie-breaker: a std::set keeps one of two elements that compare equal,
// and the set holds vertices at one point, for example a vertex and its
// orthogonal partner, which the tree's search adds to its terminal set. The
// tie-breaker must tell any two vertices apart: VertID doesn't (all
// orthogonal partners share one), the address would bring heap layout back,
// and uniqueId does, until the id counter, shared by all routers, wraps
// after 2^32 - 2 ids (about 46,000 a transaction in the scene of
// performance01). After a wrap, ids no longer follow creation order, and two
// vertices can share one; such vertices are ordered by address as a last
// resort, so that the set never merges two vertices. So two terminals at the
// same point, such as pins of two touching shapes, are ordered by which was
// created first.
struct AVOID_EXPORT CmpVertInfByPosition
{
    bool operator()(const VertInf *lhs, const VertInf *rhs) const;
};
typedef std::set<VertInf *, CmpVertInfByPosition> VertexSet;
// The ConnEnd that a hyperedge terminal was registered with, by the
// vertex it was resolved to.
typedef std::map<VertInf *, ConnEnd> VertexConnEndMap;

typedef std::vector<JunctionRef *> JunctionRefVector;
typedef std::vector<ConnEndList> ConnEndListVector;
typedef std::vector<ConnRefList> ConnRefListVector;
typedef std::vector<JunctionRefList> JunctionRefListVector;
typedef std::vector<VertexSet> VertexSetVector;

//! @brief   The HyperedgeNewAndDeletedObjectLists class stores lists of 
//!          objects created and deleted during hyperedge improvement.
//!
//! After hyperedge improvement, this information can be produced by calling
//! the Router::newAndDeletedObjectListsFromHyperedgeImprovement() method.
//! 
//! After hyperedge rerouting, this information can be produced by calling 
//! the HyperedgeRerouter::newAndDeletedObjectLists() method for each 
//! hyperedge being fully rerouted.
//!
//! The HyperedgeNewAndDeletedObjectLists::changedConnectorList attribute 
//! will only be used for hyperedge improvement and will always be empty 
//! for hyperedge rerouting.
//!
struct HyperedgeNewAndDeletedObjectLists
{
        //! A list of newly created junctions.
        JunctionRefList  newJunctionList;

        //! A list of newly created connectors.
        ConnRefList      newConnectorList;
        
        //! A list of deleted junctions.
        JunctionRefList  deletedJunctionList;

        //! A list of deleted connectors.
        ConnRefList      deletedConnectorList;
        
        //! A list of changed connectors.
        ConnRefList      changedConnectorList;
};


//! @brief   The HyperedgeRerouter class is a convenience object that can be
//!          used to register hyperedges to be rerouted, improving the
//!          placement of their junctions and connector paths.
//!
//! To work with this class, you should get a copy from the router instance
//! via a call to Router::hyperedgeRerouter().
//!
//! If you would like a particular hyperedge to be completely rerouted with
//! new junction positions then you should register it with this class via a
//! call to registerHyperedgeForRerouting.  A hyperedge can either be
//! specified as a set of terminal vertices, or as a single JunctionRef.
//! Passing a JunctionRef will cause HyperedgeRerouter to follow the attached
//! connectors and junctions to determine the hyperedge.  When you register
//! a hyperedge you get an index number that can be used to later find
//! information about it.
//!
//! The rerouting will actually occur the next time the Router processes a
//! transaction, see Router::processTransaction().  The rerouting will
//! effectively create new junctions (JunctionRefs) and connectors (ConnRefs)
//! for the hyperedge.  
//! 
//! Since hyperedges are composed of multiple connections and junction objects,
//! rerouting a hyperedge can cause creation of new or deletion of existing 
//! connectors and/or junctions.  Thus once the transaction has been completed
//! you should call the newAndDeletedObjectLists() to get an object containing
//! the lists of created and deleted junctions and connectors.  After the
//! transaction You should not use references to these deleted objects any 
//! more from your own code (since the router will free their memory at its
//! convenience) and you should refer only to the unaffected objects and the 
//! new connectors and junctions.
//!
class AVOID_EXPORT HyperedgeRerouter
{
    public:
        //! @brief  Constructor for hyperedge rerouter object.
        //!
        //! @note   You shouldn't create this object yourself.  The Router
        //!         instance has one that you can request a reference to
        //!         via Router::hyperedgeRerouter().
        //!
        HyperedgeRerouter();
        
        //! @brief  Registers a hyperedge to be fully rerouted the next time
        //!         the router processes a transaction.
        //!
        //! The new connectors are attached to the given ConnEnds.  A list
        //! with fewer than three distinct terminals is not a hyperedge: it
        //! is ignored with a warning, as an invalid hyperedge registered by
        //! junction is.  Terminals are distinct if they resolve to different
        //! vertices, so ConnEnds on the same shape pin or at the same point
        //! count once.  Terminals in a shape pin class that the shape
        //! doesn't have are a caller error: debug builds fail an assertion,
        //! and release builds print a warning and ignore the hyperedge.
        //!
        //! @param[in] terminals  The ConnEnds that form the endpoints of the
        //!                       hyperedge.
        //! @return An index that can be used to request information on the
        //!         resulting routing of the hyperedge.
        //!
        size_t registerHyperedgeForRerouting(ConnEndList terminals);

        //! @brief  Registers a hyperedge to be fully rerouted the next time
        //!         the router processes a transaction.
        //!
        //! In this case the connectors and junctions attached to the given
        //! junction will be traversed to determine the endpoints of the
        //! hyperedge.  These endpoints will then be used for the rerouting.
        //! The junctions and connectors forming the old route will be
        //! deleted.
        //!
        //! A hyperedge that is invalid (no junction has more than two
        //! connectors) is ignored, and its connectors are routed as normal
        //! ones.  If several registrations in the same transaction reach the
        //! same hyperedge, only the first is rerouted.
        //!
        //! @param[in] junction  One of the junctions that forms the
        //!                      hyperedge.
        //! @return An index that can be used to request information on the
        //!         resulting routing of the hyperedge.
        //!
        size_t registerHyperedgeForRerouting(JunctionRef *junction);

        //! @brief  Returns a HyperedgeNewAndDeletedObjectLists detailing the
        //!         lists of junctions and connectors created and deleted
        //!         during hyperedge improvement.
        //!
        //! The lists describe the last call to processTransaction().  They,
        //! and every object in them, stay valid until processTransaction()
        //! is called again.
        //!
        //! Treat objects in the "deleted" lists as deleted: until the next
        //! processTransaction() you may still compare their pointers and
        //! read their id(), but do not call any other method on them, and
        //! do not delete them yourself.  The router frees them during the
        //! next processTransaction().
        //!
        //! A registration that can't be rerouted has empty lists, and
        //! processTransaction() prints a warning about it.  This is not an
        //! error: it happens for an invalid hyperedge, a hyperedge
        //! registered twice (all but the first registration), and a
        //! registration whose junction, terminal shape, or hyperedge
        //! contents were deleted with Router::deleteJunction() or
        //! Router::deleteShape() before the transaction.
        //!
        //! Indexes start again from 0 in each transaction, so an index is
        //! only meaningful right after the transaction that rerouted its
        //! hyperedge.  An index out of range (for example after a later
        //! transaction that rerouted nothing, or before any transaction)
        //! is a programming error: debug builds fail an assertion, and
        //! release builds print a warning to stderr and return empty
        //! lists.
        //!
        //! @param  index  The index of the hyperedge to return junctions for,
        //!                as returned by registerHyperedgeForRerouting()
        //!                before the last processTransaction().
        //! @return A HyperedgeNewAndDeletedObjectLists containing lists of 
        //!         junctions and connectors created and deleted.
        //!
        HyperedgeNewAndDeletedObjectLists newAndDeletedObjectLists(
                size_t index) const;

        // @brief  The number of hyperedges that are being or have been
        //         rerouted.
        // @return The number of rerouted hyperedges.
        //
        size_t count(void) const;

    private:
        friend class Router;

        // @brief  Sets the router instance that this object operates on.
        //
        // @param[in] router  The router instance to operate on.
        //
        void setRouter(Router *router);

        ConnRefSet calcHyperedgeConnectors(void);
        // Called by Router during processTransaction().
        void performRerouting(void);
        // Called by Router at the start of processTransaction().
        void clearNewAndDeletedObjectLists(void);
        void outputInstanceToSVG(FILE *fp);
        // Called by Router::deleteShape() and Router::deleteJunction().
        void objectDeleted(const Obstacle *obstacle);
        static bool hyperedgeUses(JunctionRef *root, const Obstacle *obstacle);
        bool findAttachedObjects(size_t index, ConnRef *connector,
                JunctionRef *ignore, ConnRefSet& hyperedgeConns);
        bool findAttachedObjects(size_t index, JunctionRef *junction,
                ConnRef *ignore, ConnRefSet& hyperedgeConns);

        Router *m_router;
        ConnEndListVector m_terminals_vector;
        JunctionRefVector m_root_junction_vector;
        JunctionRefListVector m_new_junctions_vector;
        JunctionRefListVector m_deleted_junctions_vector;
        ConnRefListVector m_new_connectors_vector;
        ConnRefListVector m_deleted_connectors_vector;
        VertexSetVector m_terminal_vertices_vector;
        // Per registration: the registered ConnEnd of each terminal vertex.
        std::vector<VertexConnEndMap> m_terminal_connends_vector;
        // Per registration: true if an object it uses was deleted before the
        // transaction was processed.
        std::vector<bool> m_dropped_vector;
        VertexList m_added_vertices;
};


}

#endif
