#ifndef __PINBALLWINDOW_H__
#define __PINBALLWINDOW_H__

#include <GLFW/glfw3.h>
#include <core/SkSurface.h>
#include <gpu/ganesh/GrDirectContext.h>
#include <effects/SkRuntimeEffect.h>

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
    
    static constexpr int kSrcW = 640, kSrcH = 180;
    static constexpr int kOutW = 2560, kOutH = 720;
private:
    void drawFrame(CanvasCallback renderFunction);
    sk_sp<SkRuntimeEffect> makeEffect(const char* sksl);
    sk_sp<SkSurface> makeTarget(int w, int h, SkColorType ct);
    sk_sp<SkImage> runPass(SkRuntimeEffect* fx, SkSurface* target, SkImage* input,
                           SkSize inSize, SkSize outSize,
                           const std::function<void(SkRuntimeShaderBuilder&)>& extra = nullptr);

    int width, height;
    double time, prevTime;

    sk_sp<SkRuntimeEffect> fx0, fx1, fx2;
    sk_sp<SkSurface> sceneSurf, pass0Surf, pass1Surf, pass2Surf;
    uint64_t frameCount = 0;
    bool ntscEnabled = true;

    GLFWwindow *window = nullptr;
    sk_sp<GrDirectContext> grContext;
    sk_sp<SkSurface> surface;
    bool initialized = false;
};

#endif
