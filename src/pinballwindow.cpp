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
#include <gpu/GpuTypes.h>
#include <iostream>

static const char* kPass0Sksl = R"(
uniform shader Source;
uniform float2 SourceSize;   // input size (e.g. 640x180)
uniform float2 OutputSize;   // this pass's output (e.g. 2560x180)
uniform float  FrameCount;   // frameCount % 2

const float PI = 3.14159265;
const float CHROMA_MOD_FREQ = PI / 3.0;   // THREE_PHASE

float4 main(float2 p) {
    float2 pix_no = p;   // vertex-stage pix_no, simplified

    // texture sample (child shaders take pixel coordinates of the source)
    float3 col = Source.eval(p / OutputSize * SourceSize).rgb;

    float3 yiq = float3(
        dot(col, float3( 0.2989,  0.5870,  0.1140)),
        dot(col, float3( 0.5959, -0.2744, -0.3216)),
        dot(col, float3( 0.2115, -0.5229,  0.3114)));

    float chroma_phase = 0.6667 * PI * (mod(pix_no.y, 3.0) + FrameCount);
    float mod_phase = chroma_phase + pix_no.x * CHROMA_MOD_FREQ;

    float i_mod = cos(mod_phase);
    float q_mod = sin(mod_phase);

    yiq.yz *= float2(i_mod, q_mod);   // modulate
    yiq *= float3(1.0, 2.0, 2.0);     // cross-talk (S-Video mix_mat)
    yiq.yz *= float2(i_mod, q_mod);   // demodulate

    return float4(yiq, 1.0);
})";
static const char* kPass1Sksl = R"(
uniform shader Source;
uniform float2 SourceSize;
uniform float2 OutputSize;
uniform float luma_filter[25];
uniform float chroma_filter[25];

float3 yiq2rgb(float3 yiq) {
    return float3(
        dot(yiq, float3(1.0,  0.956,   0.6210)),
        dot(yiq, float3(1.0, -0.2720, -0.6474)),
        dot(yiq, float3(1.0, -1.1060,  1.7046)));
}

float4 main(float2 p) {
    float2 base = p / OutputSize * SourceSize - float2(0.5, 0.0);

    float3 signal = float3(0.0);
    for (int i = 0; i < 24; i++) {
        float offset = float(i);
        float3 sums = Source.eval(base + float2(offset - 24.0, 0.0)).xyz
                    + Source.eval(base + float2(24.0 - offset, 0.0)).xyz;
        signal += sums * float3(luma_filter[i], chroma_filter[i], chroma_filter[i]);
    }
    signal += Source.eval(base).xyz *
              float3(luma_filter[24], chroma_filter[24], chroma_filter[24]);

    return float4(yiq2rgb(signal), 1.0);
})";
static const char* kPass2Sksl = R"(
uniform shader Source;       // pass 1 output, e.g. 1280x180
uniform float2 SourceSize;   // 1280x180
uniform float2 OutputSize;   // 1280x720

const float NTSC_CRT_GAMMA = 2.5;
const float NTSC_DISPLAY_GAMMA = 2.1;

float3 tap(float2 pix_no, float off) {
    float3 c = Source.eval(float2(pix_no.x, pix_no.y + off)).rgb;
    return pow(c, float3(NTSC_CRT_GAMMA));
}

float4 main(float2 p) {
    float2 pix_no = p / OutputSize * SourceSize;

    float3 frame0 = tap(pix_no, -2.0);
    float3 frame1 = tap(pix_no, -1.0);
    float3 frame2 = tap(pix_no,  0.0);
    float3 frame3 = tap(pix_no,  1.0);
    float3 frame4 = tap(pix_no,  2.0);

    float offset_dist = fract(pix_no.y) - 0.5;
    float dist0 =  2.0 + offset_dist;
    float dist1 =  1.0 + offset_dist;
    float dist2 =  0.0 + offset_dist;
    float dist3 = -1.0 + offset_dist;
    float dist4 = -2.0 + offset_dist;

    float3 scanline = frame0 * exp(-5.0 * dist0 * dist0);
    scanline += frame1 * exp(-5.0 * dist1 * dist1);
    scanline += frame2 * exp(-5.0 * dist2 * dist2);
    scanline += frame3 * exp(-5.0 * dist3 * dist3);
    scanline += frame4 * exp(-5.0 * dist4 * dist4);

    return float4(pow(1.15 * scanline, float3(1.0 / NTSC_DISPLAY_GAMMA)), 1.0);
}
)";

static const float kLuma[25] = {
    -0.000012020f, -0.000022146f, -0.000013155f, -0.000012020f, -0.000049979f,
    -0.000113940f, -0.000122150f, -0.000005612f,  0.000170516f,  0.000237199f,
     0.000169640f,  0.000285688f,  0.000984574f,  0.002018683f,  0.002002275f,
    -0.000909882f, -0.007049081f, -0.013222860f, -0.012606931f,  0.002460860f,
     0.035868225f,  0.084016453f,  0.135563500f,  0.175261268f,  0.190176552f };
static const float kChroma[25] = {
    -0.000118847f, -0.000271306f, -0.000502642f, -0.000930833f, -0.001451013f,
    -0.002064744f, -0.002700432f, -0.003241276f, -0.003524948f, -0.003350284f,
    -0.002491729f, -0.000721149f,  0.002164659f,  0.006313635f,  0.011789103f,
     0.018545660f,  0.026414396f,  0.035100710f,  0.044196567f,  0.053207202f,
     0.061590275f,  0.068803602f,  0.074356193f,  0.077856564f,  0.079052396f };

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

    fx0 = makeEffect(kPass0Sksl);
    fx1 = makeEffect(kPass1Sksl);
    fx2 = makeEffect(kPass2Sksl);
    if (!fx0 || !fx1 || !fx2)
        return 1;

    sceneSurf = makeTarget(kSrcW, kSrcH, kN32_SkColorType);
    pass0Surf = makeTarget(kSrcW * 4, kSrcH, kRGBA_F32_SkColorType);
    if (!pass0Surf)   // fall back if float render isn't supported
        pass0Surf = makeTarget(kSrcW * 4, kSrcH, kRGBA_F16_SkColorType);
    pass1Surf = makeTarget(kSrcW * 2, kSrcH, kN32_SkColorType);
    pass2Surf = makeTarget(kSrcW * 2, kOutH, kN32_SkColorType);

    if (!sceneSurf || !pass0Surf || !pass1Surf || !pass2Surf)
    {
        std::cerr << "Failed to create offscreen targets (float render unsupported?)" << std::endl;
        return 1;
    }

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

    SkCanvas* win = surface->getCanvas();
    win->restoreToCount(1);
    win->resetMatrix();
    win->clear(SK_ColorBLACK);

    SkCanvas* sc = sceneSurf->getCanvas();
    sc->restoreToCount(1);
    sc->resetMatrix();
    sc->clear(SK_ColorBLACK);
    {
        SkAutoCanvasRestore guard(sc, true);
        if (renderFunction != nullptr)
            renderFunction(sc);
    }
    sk_sp<SkImage> scene = sceneSurf->makeImageSnapshot();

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

    win->translate(offX, offY);
    win->scale(scale / 80.f, scale / 80.f);
    win->clipRect(SkRect::MakeWH(kOutW, kOutH));

    if (ntscEnabled)
    {
        auto p0 = runPass(fx0.get(), pass0Surf.get(), scene.get(),
            {kSrcW, kSrcH}, {kSrcW * 4.f, (float)kSrcH}, [&](SkRuntimeShaderBuilder& b) {
                b.uniform("FrameCount") = (float)(frameCount % 2);
            });
        auto p1 = runPass(fx1.get(), pass1Surf.get(), p0.get(),
            {kSrcW * 4.f, (float)kSrcH}, {kSrcW * 2.f, (float)kSrcH}, [&](SkRuntimeShaderBuilder& b) {
                b.uniform("luma_filter").set(kLuma, 25);
                b.uniform("chroma_filter").set(kChroma, 25);
            });
        auto p2 = runPass(fx2.get(), pass2Surf.get(), p1.get(),
            {kSrcW * 2.f, (float)kSrcH}, {kSrcW * 2.f, (float)kOutH});

        win->drawImageRect(p2, SkRect::MakeWH(kOutW, kOutH),
            SkSamplingOptions(SkFilterMode::kLinear), nullptr);   // pass 3
    }
    else
    {
        win->drawImageRect(scene, SkRect::MakeWH(kOutW, kOutH),
                           SkSamplingOptions(SkFilterMode::kNearest), nullptr);
    }

    grContext->flushAndSubmit(surface.get());
    ++frameCount;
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

sk_sp<SkRuntimeEffect> PinballWindow::makeEffect(const char* sksl)
{
    auto r = SkRuntimeEffect::MakeForShader(SkString(sksl));
    if (!r.effect)
        std::cerr << "SkSL error: " << r.errorText.c_str() << std::endl;
    return r.effect;
}

sk_sp<SkSurface> PinballWindow::makeTarget(int w, int h, SkColorType ct)
{
    SkImageInfo info = SkImageInfo::Make(w, h, ct, kPremul_SkAlphaType);
    return SkSurfaces::RenderTarget(grContext.get(), skgpu::Budgeted::kNo, info);
}

sk_sp<SkImage> PinballWindow::runPass(SkRuntimeEffect* fx, SkSurface* target, SkImage* input,
                                      SkSize inSize, SkSize outSize,
                                      const std::function<void(SkRuntimeShaderBuilder&)>& extra)
{
    SkRuntimeShaderBuilder b(sk_ref_sp(fx));
    b.child("Source") = input->makeShader(SkSamplingOptions(SkFilterMode::kNearest));
    b.uniform("SourceSize") = SkV2{ inSize.width(), inSize.height() };
    b.uniform("OutputSize") = SkV2{ outSize.width(), outSize.height() };
    b.uniform("luma_filter").set(kLuma, 25);
    b.uniform("chroma_filter").set(kChroma, 25);
    if (extra) extra(b);

    SkPaint paint;
    paint.setShader(b.makeShader());
    paint.setBlendMode(SkBlendMode::kSrc);
    target->getCanvas()->drawRect(SkRect::MakeWH(outSize.width(), outSize.height()), paint);
    return target->makeImageSnapshot();
}

PinballWindow::PinballWindow() {}

PinballWindow::~PinballWindow()
{
    if (window)
        glfwMakeContextCurrent(window);
    pass2Surf.reset(); pass1Surf.reset(); pass0Surf.reset(); sceneSurf.reset();
    fx0.reset(); fx1.reset(); fx2.reset();
    surface.reset();
    grContext.reset();
    if (window)
        glfwDestroyWindow(window);
    glfwTerminate();}
