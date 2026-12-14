// Routes the scene in scenes/slowrouting.cpp, which the benchmarks also route.
#include "libavoid/libavoid.h"
#include "scenes/scenes.h"
using namespace Avoid;
int main(void) {
    Router *router = AvoidScenes::slowRouting();
    router->processTransaction();
    router->outputDiagram(IMAGE_OUTPUT_PATH "output/slowrouting");

    /*
    for (int i = 0; i < 1; ++i)
    {
           router->moveShape(shapeRef396658490, 0.1, 0.1);
           router->processTransaction();
    }
    */
    
    delete router;
    return 0;
}
