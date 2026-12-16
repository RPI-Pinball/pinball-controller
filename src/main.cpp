#include "pinballwindow.h"
#include <cstdlib>

int main(int argc, char *argv[])
{
    PinballWindow window;

    int width = 2560;
    int height = 720;

    if (argc == 3)
    {
        width = atoi(argv[1]);
        height = atoi(argv[2]);
    }

    if (window.init(width, height))
        return EXIT_FAILURE;

    while (!window.update())
    {
    }

    return EXIT_SUCCESS;
}
