#include "utils.h"
#include "pinballwindow.h"
#include <core/SkCanvas.h>
#include <cstdlib>

int render(SkCanvas *canvas)
{
    canvas->clear(SK_ColorCYAN);

    return 0;
}

int main(int argc, char *argv[])
{
    PinballWindow window;

    int width = 2560;

    if (argc == 2)
    {
        width = atoi(argv[1]);
    }

    if (window.init(width))
        return EXIT_FAILURE;

    while (!window.update(render)) {}

    return EXIT_SUCCESS;
}
