#include "GLFW/glfw3.h"
#include "utils.h"
#include "pinballwindow.h"
#include <core/SkCanvas.h>
#include <core/SkPaint.h>
#include <core/SkColorSpace.h>
#include <gpu/ganesh/SkSurfaceGanesh.h>
#include <gpu/ganesh/gl/GrGLBackendSurface.h>
#include <gpu/ganesh/gl/GrGLDirectContext.h>
#include <gpu/ganesh/gl/GrGLInterface.h>
#include <gpu/ganesh/gl/GrGLTypes.h>
#include <gpu/ganesh/gl/GrGLAssembleInterface.h>
#include <gpu/ganesh/GrBackendSurface.h>
#include <iostream>

static void glfwErrorCallback(int error, const char *description)
{
    UNUSED(error);
    std::cerr << "Error: " << description << std::endl;
}

static GrGLFuncPtr glGetProc(void *ctx, const char name[])
{
    UNUSED(ctx);
    return reinterpret_cast<GrGLFuncPtr>(glfwGetProcAddress(name));
}

int PinballWindow::init(int width)
{
    this->width = width;
    this->height = width * 9 / 32;

    glfwSetErrorCallback(glfwErrorCallback);

    glfwInitHint(GLFW_PLATFORM, GLFW_ANY_PLATFORM);
    if (!glfwInit())
    {
        std::cerr << "Failed to initialize GLFW" << std::endl;
        return 1;
    }

    time = 0;
    prevTime = 0;

    glfwWindowHint(GLFW_CLIENT_API, GLFW_OPENGL_ES_API);
    glfwWindowHint(GLFW_CONTEXT_CREATION_API, GLFW_EGL_CONTEXT_API);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);
    glfwWindowHint(GLFW_STENCIL_BITS, 8);
    glfwWindowHint(GLFW_SAMPLES, 0);

    std::cout << "Creating window of size " << width << 'x' << height << std::endl;
    window = glfwCreateWindow(width, height, "RPI Pinball", NULL, NULL);
    if (!window)
    {
        std::cerr << "Failed to create GLFW window" << std::endl;
        return 1;
    }

    glfwSetWindowAspectRatio(window, 32, 9);
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);

    sk_sp<const GrGLInterface> iface = GrGLMakeAssembledInterface(nullptr, glGetProc);
    if (!iface)
    {
        std::cerr << "Failed to create Skia GL interface" << std::endl;
        return 1;
    }

    grContext = GrDirectContexts::MakeGL(iface);
    if (!grContext)
    {
        std::cerr << "Failed to create Skia GrDirectContext" << std::endl;
        return 1;
    }

    initialized = true;
    return 0;

    initialized = true;
    return 0;
}

void PinballWindow::drawFrame(CanvasCallback renderFunction)
{
    int fbw = 0, fbh = 0;
    glfwGetFramebufferSize(window, &fbw, &fbh);
    if (fbw == 0 || fbh == 0)
        return; // minimized

    if (!surface || fbw != width || fbh != height)
    {
        GrGLFramebufferInfo fbInfo{};
        fbInfo.fFBOID = 0;
        fbInfo.fFormat = 0x8058; // GL_RGBA8

        GrBackendRenderTarget rt = GrBackendRenderTargets::MakeGL(fbw, fbh, 0, 8, fbInfo);
        surface = SkSurfaces::WrapBackendRenderTarget(grContext.get(), rt, kBottomLeft_GrSurfaceOrigin, kRGBA_8888_SkColorType, nullptr, nullptr);
        if (!surface)
        {
            std::cerr << "WrapBackendRenderTarget failed" << std::endl;
            return;
        }
        width = fbw;
        height = fbh;
    }

    SkCanvas* canvas = surface->getCanvas();
    const float targetAspect = 32.f / 9.f;
    float scale, offX = 0, offY = 0;
    if ((float)fbw / fbh > targetAspect)
    {
        scale = fbh / 9.f;
        offX = (fbw - 32.f * scale) / 2.f;
    }
    else
    {
        scale = fbw / 32.f;
        offY = (fbh - 9.f * scale) / 2.f;
    }

    canvas->restoreToCount(1);
    canvas->resetMatrix();
    canvas->clear(SK_ColorBLACK);
    canvas->translate(offX, offY);
    canvas->scale(scale / 80.f, scale / 80.f);
    canvas->clipRect(SkRect::MakeWH(2560, 720));

    if (renderFunction != nullptr)
        renderFunction(canvas);

    grContext->flushAndSubmit(surface.get());
}

int PinballWindow::update(CanvasCallback renderFunction)
{
    if (glfwWindowShouldClose(window))
        return 1;

    glfwPollEvents();
    drawFrame(renderFunction);
    glfwSwapBuffers(window);

    return 0;
}

PinballWindow::PinballWindow() {}

PinballWindow::~PinballWindow()
{
    if (window)
        glfwMakeContextCurrent(window);
    surface.reset();
    grContext.reset();
    if (window)
        glfwDestroyWindow(window);
    glfwTerminate();}
