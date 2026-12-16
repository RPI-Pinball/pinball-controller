#include "utils.h"
#include "pinballwindow.h"
#include <gpu/vk/VulkanBackendContext.h>
#include <gpu/ganesh/GrDirectContext.h>
#include <gpu/ganesh/vk/GrVkDirectContext.h>
#include <iostream>

static void glfwErrorCallback(int error, const char *description)
{
    UNUSED(error);
    std::cerr << "Error: " << description << std::endl;
}

int PinballWindow::init(int width, int height)
{
    this->width = width;
    this->height = height;

    glfwSetErrorCallback(glfwErrorCallback);

    glfwInitHint(GLFW_PLATFORM, GLFW_PLATFORM_WAYLAND);
    if (!glfwInit())
    {
        std::cerr << "Failed to initialize GLFW" << std::endl;
        return 1;
    }

    if (!glfwVulkanSupported())
    {
        std::cerr << "Vulkan not supported" << std::endl;
        return 1;
    }

    std::cout << "Creating window of size " << width << 'x' << height << std::endl;
    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
    window = glfwCreateWindow(width, height, "RPI Pinball", NULL, NULL);
    if (!window)
    {
        std::cerr << "Failed to create GLFW window" << std::endl;
        return 1;
    }

    std::cout << "GLFW platform: " << glfwGetPlatform() << std::endl;  // 0x60001 Win32, 0x60002 Cocoa, 0x60003 Wayland, 0x60004 X11

    uint32_t n = 0;
    const char** glfwExts = glfwGetRequiredInstanceExtensions(&n);
    if (!glfwExts)
    {
        std::cerr << "GLFW could not determine required Vulkan extensions" << std::endl;
        return 1;
    }
    instExts = std::vector<const char*>(glfwExts, glfwExts + n);
    devExts = { VK_KHR_SWAPCHAIN_EXTENSION_NAME };

    vkb::InstanceBuilder builder;
    auto instRet = builder
        .set_app_name("RPI Pinball")
        .request_validation_layers()
        .use_default_debug_messenger()
        .set_minimum_instance_version(1, 1)
        .require_api_version(1, 1)
        .enable_extensions(instExts)
        .build();
    if (!instRet)
    {
        std::cerr << "Failed to create Vulkan instance. Error: " << instRet.error().message() << std::endl;
        return 1;
    }
    vkbInst = instRet.value();

    surface = VK_NULL_HANDLE;
    VkResult glfwResult = glfwCreateWindowSurface(vkbInst, window, nullptr, &surface);
    if (glfwResult != VK_SUCCESS)
    {
        std::cerr << "Failed to select create window surface. Error: " << std::to_string(glfwResult) << std::endl;
        return 1;
    }

    vkb::PhysicalDeviceSelector selector{ vkbInst };
    auto physRet = selector.set_surface(surface).add_required_extension(VK_KHR_SWAPCHAIN_EXTENSION_NAME).select();
    if (!physRet)
    {
        std::cerr << "Failed to select Vulkan Physical Device. Error: " << physRet.error().message() << std::endl;
        if (physRet.error() == vkb::PhysicalDeviceError::no_suitable_device)
        {
            const auto& detailedReasons = physRet.detailed_failure_reasons();
            if (!detailedReasons.empty())
            {
                std::cerr << "GPU Selection failure reasons:\n";
                for (const std::string& reason : detailedReasons)
                    std::cerr << reason << "\n";
                std::cerr << std::flush;
            }
        }
        return 1;
    }

    vkb::DeviceBuilder deviceBuilder{ physRet.value() };
    auto devRet = deviceBuilder.build();
    if (!devRet)
    {
        std::cerr << "Failed to create Vulkan device. Error: " << devRet.error().message() << std::endl;
        return 1;
    }
    vkbDevice = devRet.value();

    device = vkbDevice.device;

    // Get the graphics queue with a helper function
    auto graphicsQueueRet = vkbDevice.get_queue(vkb::QueueType::graphics);
    if (!graphicsQueueRet)
    {
        std::cerr << "Failed to get graphics queue. Error: " << graphicsQueueRet.error().message() << std::endl;
        return 1;
    }
    graphicsQueue = graphicsQueueRet.value();
    graphicsQueueFamily = vkbDevice.get_queue_index(vkb::QueueType::graphics).value();

    if (createSwapchain())
        return 1;
    if (initSkia())
        return 1;

    initialized = true;
    return 0;
}

int PinballWindow::createSwapchain()
{
    int fbw, fbh;
    glfwGetFramebufferSize(window, &fbw, &fbh);

    vkb::SwapchainBuilder swapchainBuilder{ vkbDevice };
    auto swapRet = swapchainBuilder
        .set_desired_format({ VK_FORMAT_B8G8R8A8_UNORM, VK_COLOR_SPACE_SRGB_NONLINEAR_KHR })
        .set_desired_extent(fbw, fbh)
        .add_image_usage_flags(VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT)
        .set_old_swapchain(vkbSwapchain)
        .build();
    if (!swapRet)
    {
        std::cout << swapRet.error().message() << std::endl;
        return 1;
    }
    vkb::destroy_swapchain(vkbSwapchain); // Delete old one if it exists
    vkbSwapchain = swapRet.value();

    return 0;
}

void PinballWindow::recreateSwapchain()
{
    int w = 0, h = 0;
    glfwGetFramebufferSize(window, &w, &h);
    while (w == 0 || h == 0)
    {
        glfwWaitEvents();
        glfwGetFramebufferSize(window, &w, &h);
    }
    vkDeviceWaitIdle(device);
    createSwapchain();
}

int PinballWindow::initSkia()
{
    skgpu::VulkanGetProc getProc = [](const char* name, VkInstance i, VkDevice d) -> PFN_vkVoidFunction
    {
        PFN_vkVoidFunction fn = d ? vkGetDeviceProcAddr(d, name) : vkGetInstanceProcAddr(i, name);
        if (!fn) std::cerr << "Skia getProc: unresolved " << name << std::endl;
        return fn;
    };

    skExts.init(getProc, vkbInst.instance, vkbDevice.physical_device.physical_device,
                (uint32_t)instExts.size(), instExts.data(),
                (uint32_t)devExts.size(), devExts.data());

    VkPhysicalDeviceFeatures feats{};
    vkGetPhysicalDeviceFeatures(vkbDevice.physical_device.physical_device, &feats);
    skgpu::VulkanBackendContext ctx{};
    ctx.fInstance = vkbInst.instance;
    ctx.fPhysicalDevice = vkbDevice.physical_device.physical_device;
    ctx.fDevice = vkbDevice.device;
    ctx.fQueue = graphicsQueue;
    ctx.fGraphicsQueueIndex = graphicsQueueFamily;
    ctx.fMaxAPIVersion = VK_API_VERSION_1_1;
    ctx.fVkExtensions = &skExts;
    ctx.fGetProc = getProc;
    ctx.fProtectedContext = skgpu::Protected::kNo;
    ctx.fMemoryAllocator = nullptr;
    ctx.fDeviceFeatures = &feats;

    grContext = GrDirectContexts::MakeVulkan(ctx);
    if (!grContext)
    {
        std::cerr << "Failed to create Skia GrDirectContext" << std::endl;
        return 1;
    }

    VkSemaphoreCreateInfo sci{};
    sci.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
    vkCreateSemaphore(device, &sci, nullptr, &acquireSem);
    vkCreateSemaphore(device, &sci, nullptr, &renderSem);
    return 0;
}

int PinballWindow::update()
{
    if (glfwWindowShouldClose(window))
        return 1;

    glfwPollEvents();

    return 0;
}

PinballWindow::PinballWindow() {}

PinballWindow::~PinballWindow()
{
    if (device != VK_NULL_HANDLE)
        vkDeviceWaitIdle(device);

    grContext.reset();
    if (acquireSem)
        vkDestroySemaphore(device, acquireSem, nullptr);
    if (renderSem)
        vkDestroySemaphore(device, renderSem, nullptr);

    if (vkbSwapchain != NULL)
        vkb::destroy_swapchain(vkbSwapchain);
    if (vkbDevice != NULL)
        vkb::destroy_device(vkbDevice);
    if (vkbInst != NULL && surface != NULL)
        vkb::destroy_surface(vkbInst, surface);
    if (vkbInst != NULL)
        vkb::destroy_instance(vkbInst);
    if (window != NULL)
        glfwDestroyWindow(window);
    glfwTerminate();
}
