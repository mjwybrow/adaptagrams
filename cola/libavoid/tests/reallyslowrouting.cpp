// Routes the scene in scenes/reallyslowrouting.cpp, which the benchmarks also route.
#include "libavoid/libavoid.h"
#include "scenes/scenes.h"
using namespace Avoid;
int main(void) {
    Router *router = AvoidScenes::reallySlowRouting();
    router->processTransaction();
    router->outputDiagram(IMAGE_OUTPUT_PATH "output/reallyslowrouting");
    delete router;
    return 0;
}
