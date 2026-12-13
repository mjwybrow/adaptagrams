/*
 * Regression tests for ShapeRef::transformConnectionPinPositions() with
 * absolute pin offsets on a non-square shape.
 *
 * A pin's absolute offsets are measured from the bounding box of the shape,
 * so they must be re-expressed when the shape is rotated or flipped.  For
 * CW90 and CW270 the width and height of that bounding box are exchanged,
 * which is where the offsets end up being mirrored along the wrong dimension
 * if the two are mixed up.  That only shows up for a shape that is not square,
 * hence the 60 x 40 shape used throughout.
 *
 * The pins cover the absolute offset forms the method has to handle: the
 * ATTACH_POS_MIN_OFFSET / ATTACH_POS_MAX_OFFSET shorthands, an offset equal
 * to the box width/height (equivalent to ATTACH_POS_MAX_OFFSET), ordinary
 * interior offsets, an offset outside the shape, and a boundary pin with a
 * non-zero insideOffset.  Note that a plain offset of -1 cannot be used, as
 * that value is ATTACH_POS_MAX_OFFSET.
 *
 * Expected pin positions are derived from the positions reported before each
 * step, so the checks do not duplicate the offset bookkeeping under test.
 */

#include <cmath>
#include <cstdio>
#include <iostream>
#include <vector>

#include "libavoid/libavoid.h"
#include "libavoid/connectionpin.h"

namespace
{

// Non-square shape, 60 x 40, in libavoid coordinates (Y axis downwards).
const Avoid::Point kShapeMin(50.0, 40.0);
const Avoid::Point kShapeMax(110.0, 80.0);
const Avoid::Point kCentre(80.0, 60.0);

struct PinDef
{
    const char *name;
    unsigned int classId;
    double xOffset;
    double yOffset;
    double insideOffset;
    Avoid::ConnDirFlags dirs;
};

const PinDef kPinDefs[] = {
    { "min_edge",   1, Avoid::ATTACH_POS_MIN_OFFSET, 10.0,  0.0, Avoid::ConnDirLeft },
    { "max_edge",   2, Avoid::ATTACH_POS_MAX_OFFSET, 30.0,  0.0, Avoid::ConnDirRight },
    { "far_corner", 3, 60.0,                          40.0,  0.0, Avoid::ConnDirRight },
    { "interior",   4, 20.0,                          10.0,  0.0, Avoid::ConnDirUp },
    { "outside",    5, -5.0,                          10.0,  0.0, Avoid::ConnDirLeft },
    { "inset_min",  6, Avoid::ATTACH_POS_MIN_OFFSET, Avoid::ATTACH_POS_MIN_OFFSET,
                      2.5, Avoid::ConnDirUp }
};

const size_t kPinCount = sizeof(kPinDefs) / sizeof(kPinDefs[0]);

const Avoid::ShapeTransformationType kTransforms[] = {
    Avoid::TransformationType_CW90, Avoid::TransformationType_CW180,
    Avoid::TransformationType_CW270, Avoid::TransformationType_FlipX,
    Avoid::TransformationType_FlipY
};
const char *const kTransformNames[] = { "cw90", "cw180", "cw270", "flipX", "flipY" };
const size_t kTransformCount = sizeof(kTransforms) / sizeof(kTransforms[0]);

struct PinState
{
    Avoid::ShapeConnectionPin *pin;
    Avoid::Point pos;
    Avoid::ConnDirFlags dirs;
};

struct Scene
{
    Avoid::Router *router;
    Avoid::ShapeRef *shape;
    std::vector<PinState> pins;
};

bool approx(const double a, const double b)
{
    return std::fabs(a - b) < 1e-6;
}

bool samePoint(const Avoid::Point &a, const Avoid::Point &b)
{
    return approx(a.x, b.x) && approx(a.y, b.y);
}

// Rotations are clockwise in libavoid's coordinate system, where the Y axis
// points downwards (see connend.h).
Avoid::Point transformPoint(const Avoid::Point &p, const Avoid::Point &c,
        const Avoid::ShapeTransformationType t)
{
    const double x = p.x - c.x;
    const double y = p.y - c.y;

    switch (t)
    {
        case Avoid::TransformationType_CW90:
            return Avoid::Point(c.x - y, c.y + x);
        case Avoid::TransformationType_CW180:
            return Avoid::Point(c.x - x, c.y - y);
        case Avoid::TransformationType_CW270:
            return Avoid::Point(c.x + y, c.y - x);
        case Avoid::TransformationType_FlipX:
            return Avoid::Point(c.x - x, c.y + y);
        case Avoid::TransformationType_FlipY:
            return Avoid::Point(c.x + x, c.y - y);
    }
    return p;
}

Avoid::ConnDirFlags transformDirs(const Avoid::ConnDirFlags dirs,
        const Avoid::ShapeTransformationType t)
{
    const Avoid::ConnDirFlags all[4] = { Avoid::ConnDirUp, Avoid::ConnDirRight,
            Avoid::ConnDirDown, Avoid::ConnDirLeft };
    // Source direction index for Up, Right, Down and Left respectively.
    int src[4] = { 0, 1, 2, 3 };

    switch (t)
    {
        case Avoid::TransformationType_CW90:
            src[0] = 3; src[1] = 0; src[2] = 1; src[3] = 2;
            break;
        case Avoid::TransformationType_CW180:
            src[0] = 2; src[1] = 3; src[2] = 0; src[3] = 1;
            break;
        case Avoid::TransformationType_CW270:
            src[0] = 1; src[1] = 2; src[2] = 3; src[3] = 0;
            break;
        case Avoid::TransformationType_FlipX:
            src[0] = 0; src[1] = 3; src[2] = 2; src[3] = 1;
            break;
        case Avoid::TransformationType_FlipY:
            src[0] = 2; src[1] = 1; src[2] = 0; src[3] = 3;
            break;
    }

    Avoid::ConnDirFlags result = Avoid::ConnDirNone;
    for (int k = 0; k < 4; ++k)
    {
        if (dirs & all[src[k]])
        {
            result |= all[k];
        }
    }
    return result;
}

void buildScene(Scene &scene)
{
    scene.router = new Avoid::Router(Avoid::OrthogonalRouting);
    scene.router->setRoutingPenalty(Avoid::segmentPenalty, 50);

    Avoid::Rectangle rect(kShapeMin, kShapeMax);
    scene.shape = new Avoid::ShapeRef(scene.router, rect);

    for (size_t i = 0; i < kPinCount; ++i)
    {
        const PinDef &def = kPinDefs[i];
        PinState state;
        state.pin = new Avoid::ShapeConnectionPin(scene.shape, def.classId,
                def.xOffset, def.yOffset, false, def.insideOffset, def.dirs);
        state.pos = state.pin->position(scene.shape->polygon());
        state.dirs = state.pin->directions();
        scene.pins.push_back(state);
    }

    // Connectors attached to a couple of the pins, so that the pin
    // modification path is exercised as well.
    Avoid::Rectangle srcRect1(Avoid::Point(0.0, 0.0), Avoid::Point(10.0, 10.0));
    Avoid::ShapeRef *srcShape1 = new Avoid::ShapeRef(scene.router, srcRect1);
    Avoid::Rectangle srcRect2(Avoid::Point(0.0, 90.0), Avoid::Point(20.0, 100.0));
    Avoid::ShapeRef *srcShape2 = new Avoid::ShapeRef(scene.router, srcRect2);

    for (int i = 0; i < 2; ++i)
    {
        Avoid::ShapeRef *srcShape = (i == 0) ? srcShape1 : srcShape2;
        new Avoid::ShapeConnectionPin(srcShape, Avoid::CONNECTIONPIN_CENTRE,
                Avoid::ATTACH_POS_CENTRE, Avoid::ATTACH_POS_CENTRE, true, 0.0,
                Avoid::ConnDirNone);
        new Avoid::ConnRef(scene.router,
                Avoid::ConnEnd(srcShape, Avoid::CONNECTIONPIN_CENTRE),
                Avoid::ConnEnd(scene.shape, kPinDefs[i].classId));
    }

    scene.router->processTransaction();
}

// Applies a transform to the shape and checks every pin against the geometry
// of that transform.  The pin offsets have to be re-expressed before the
// shape geometry is updated, which is the order used here.
bool applyAndCheck(Scene &scene, const Avoid::ShapeTransformationType t,
        const char *stepName, const char *diagramName)
{
    scene.shape->transformConnectionPinPositions(t);

    const Avoid::Polygon &oldPoly = scene.shape->polygon();
    Avoid::Polygon newPoly((int) oldPoly.size());
    for (size_t i = 0; i < oldPoly.size(); ++i)
    {
        newPoly.setPoint(i, transformPoint(oldPoly.at(i), kCentre, t));
    }
    scene.router->moveShape(scene.shape, newPoly);
    scene.router->processTransaction();

    if (diagramName)
    {
        scene.router->outputDiagram(diagramName);
    }

    bool ok = true;
    const Avoid::Polygon &poly = scene.shape->polygon();

    for (size_t i = 0; i < scene.pins.size(); ++i)
    {
        PinState &state = scene.pins[i];
        const Avoid::Point expected = transformPoint(state.pos, kCentre, t);
        const Avoid::ConnDirFlags expectedDirs = transformDirs(state.dirs, t);
        const Avoid::Point actual = state.pin->position(poly);
        const Avoid::ConnDirFlags actualDirs = state.pin->directions();

        if ( ! samePoint(actual, expected))
        {
            std::cerr << stepName << " " << kPinDefs[i].name
                      << " position mismatch: got (" << actual.x << ", "
                      << actual.y << "), expected (" << expected.x << ", "
                      << expected.y << ")\n";
            ok = false;
        }
        if (actualDirs != expectedDirs)
        {
            std::cerr << stepName << " " << kPinDefs[i].name
                      << " direction mismatch: got " << actualDirs
                      << ", expected " << expectedDirs << "\n";
            ok = false;
        }

        state.pos = actual;
        state.dirs = actualDirs;
    }

    return ok;
}

// Every transform applied on its own, so that a failure is attributed to the
// transform that actually caused it.
int testEachTransform(void)
{
    int failures = 0;

    for (size_t i = 0; i < kTransformCount; ++i)
    {
        Scene scene;
        buildScene(scene);
        if ( ! applyAndCheck(scene, kTransforms[i], kTransformNames[i], NULL))
        {
            ++failures;
        }
        delete scene.router;
    }

    return failures;
}

// The transforms applied one after another, as a caller would do for a
// shape that is transformed repeatedly.
int testTransformSequence(void)
{
    Scene scene;
    buildScene(scene);
    scene.router->outputDiagram("output/connectionpinRegression-1");
    std::cout << "initial diagram: output/connectionpinRegression-1\n";

    int failures = 0;
    for (size_t i = 0; i < kTransformCount; ++i)
    {
        char diagramName[64];
        snprintf(diagramName, sizeof(diagramName),
                "output/connectionpinRegression-%lu", (unsigned long) (i + 2));
        if ( ! applyAndCheck(scene, kTransforms[i], kTransformNames[i],
                diagramName))
        {
            ++failures;
        }
        std::cout << kTransformNames[i] << " diagram: " << diagramName << "\n";
    }
    delete scene.router;

    return failures;
}

// Four clockwise quarter turns must return both the shape and every pin to
// where they started.
int testRotationCycle(void)
{
    Scene scene;
    buildScene(scene);

    const Avoid::Point startMin = scene.shape->polygon().offsetBoundingBox(0.0).min;
    const Avoid::Point startMax = scene.shape->polygon().offsetBoundingBox(0.0).max;
    const std::vector<PinState> start = scene.pins;

    int failures = 0;
    for (int i = 0; i < 4; ++i)
    {
        if ( ! applyAndCheck(scene, Avoid::TransformationType_CW90, "cw90-cycle",
                NULL))
        {
            ++failures;
        }
    }

    const Avoid::Box now = scene.shape->polygon().offsetBoundingBox(0.0);
    if ( ! samePoint(now.min, startMin) || ! samePoint(now.max, startMax))
    {
        std::cerr << "rotation cycle shape mismatch: got (" << now.min.x << ", "
                  << now.min.y << ")-(" << now.max.x << ", " << now.max.y
                  << "), expected (" << startMin.x << ", " << startMin.y
                  << ")-(" << startMax.x << ", " << startMax.y << ")\n";
        ++failures;
    }

    for (size_t i = 0; i < scene.pins.size(); ++i)
    {
        if ( ! samePoint(scene.pins[i].pos, start[i].pos))
        {
            std::cerr << "rotation cycle " << kPinDefs[i].name
                      << " position mismatch: got (" << scene.pins[i].pos.x
                      << ", " << scene.pins[i].pos.y << "), expected ("
                      << start[i].pos.x << ", " << start[i].pos.y << ")\n";
            ++failures;
        }
        if (scene.pins[i].dirs != start[i].dirs)
        {
            std::cerr << "rotation cycle " << kPinDefs[i].name
                      << " direction mismatch: got " << scene.pins[i].dirs
                      << ", expected " << start[i].dirs << "\n";
            ++failures;
        }
    }
    delete scene.router;

    return failures;
}

} // namespace

int main(void)
{
    const int failures = testEachTransform() + testTransformSequence() +
            testRotationCycle();

    if (failures != 0)
    {
        std::cerr << failures << " connection pin transform check(s) failed\n";
        return 1;
    }
    std::cout << "All connection pin transform checks passed\n";
    return 0;
}
