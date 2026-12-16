#ifndef __PINBALLWINDOW_H__
#define __PINBALLWINDOW_H__

#define GLFW_INCLUDE_NONE
#define GLFW_INCLUDE_VULKAN
#include <vulkan/vulkan.h>
#include <vulkan/vulkan_core.h>
#include <VkBootstrap.h>
#include <GLFW/glfw3.h>
#include <core/SkSurface.h>
#include <gpu/vk/VulkanExtensions.h>
#include <vector>

class PinballWindow
{
public:
    PinballWindow();
    ~PinballWindow();
    PinballWindow(const PinballWindow&) = delete;
    PinballWindow& operator=(const PinballWindow&) = delete;

    int init(int width, int height); // Returns 1 on error
    int update(); // Returns 1 on should exit or error

    bool isInitialized() { return initialized; }
private:
    int initSkia();
    int createSwapchain();
    void recreateSwapchain();

    int width;
    int height;
    GLFWwindow *window;
    VkDevice device;
    VkQueue graphicsQueue;
    VkSurfaceKHR surface;
    uint32_t graphicsQueueFamily = 0;
    std::vector<const char*> instExts;
    std::vector<const char*> devExts;

    std::vector<VkImage> swapchainImages;
    skgpu::VulkanExtensions skExts;
    sk_sp<GrDirectContext> grContext;
    VkSemaphore acquireSem = VK_NULL_HANDLE;
    VkSemaphore renderSem = VK_NULL_HANDLE;

    vkb::Swapchain vkbSwapchain;
    vkb::Device vkbDevice;
    vkb::Instance vkbInst;

    bool initialized = false;
};

#endif
