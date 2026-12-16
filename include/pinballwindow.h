#ifndef __PINBALLWINDOW_H__
#define __PINBALLWINDOW_H__

#include <GLFW/glfw3.h>
#include <core/SkSurface.h>
#include <gpu/ganesh/GrDirectContext.h>

typedef int (*CanvasCallback)(SkCanvas*);

class PinballWindow
{
public:
    PinballWindow();
    ~PinballWindow();
    PinballWindow(const PinballWindow&) = delete;
    PinballWindow& operator=(const PinballWindow&) = delete;

    int init(int width); // Returns 1 on error
    int update(CanvasCallback renderFunction); // Returns 1 on should exit or error

    bool isInitialized() { return initialized; }
private:
    void drawFrame(CanvasCallback renderFunction);

    int width, height;
    double time, prevTime;

    GLFWwindow *window = nullptr;
    sk_sp<GrDirectContext> grContext;
    sk_sp<SkSurface> surface;
    bool initialized = false;
};

#endif
