#include "app/Assets.hpp"
#include "core/Home.hpp"
#include "ui/App.hpp"
#include "ui/Theme.hpp"
#include "ui/Widgets.hpp"

#include <GLFW/glfw3.h>
#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>
#include <stb_image.h>

#include <memory>
#include <vector>

namespace {

using namespace mammoth::app;

App* running = nullptr;

GLuint upload(std::span<const std::uint8_t> png, GLFWimage* icon = nullptr) {
    int width = 0;
    int height = 0;
    stbi_uc* pixels = stbi_load_from_memory(png.data(), static_cast<int>(png.size()), &width, &height, nullptr, 4);
    if (pixels == nullptr) {
        return 0;
    }
    GLuint texture = 0;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
    // opengl32 on Windows stops at 1.1, the driver has the rest
    using GenerateMipmap = void (*)(GLenum);
    if (const auto generate = reinterpret_cast<GenerateMipmap>(glfwGetProcAddress("glGenerateMipmap"))) {
        generate(GL_TEXTURE_2D);
    } else {
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    }
    if (icon != nullptr) {
        *icon = {width, height, pixels};
    } else {
        stbi_image_free(pixels);
    }
    return texture;
}

void dropped(GLFWwindow*, int count, const char** paths) {
    std::vector<std::filesystem::path> list;
    for (int index = 0; index < count; ++index) {
        list.emplace_back(reinterpret_cast<const char8_t*>(paths[index]));
    }
    if (running != nullptr) {
        running->drop(std::move(list));
    }
}

}

#ifdef _WIN32
#include <windows.h>
int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
#else
int main() {
#endif
    home::install_runtime();
    if (glfwInit() == GLFW_FALSE) {
        return 1;
    }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 2);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);
    glfwWindowHint(GLFW_SCALE_TO_MONITOR, GLFW_TRUE);
    glfwWindowHint(GLFW_SAMPLES, 4);
    GLFWwindow* window = glfwCreateWindow(1120, 740, "Mammoth", nullptr, nullptr);
    if (window == nullptr) {
        glfwTerminate();
        return 1;
    }
    glfwSetWindowSizeLimits(window, 900, 600, GLFW_DONT_CARE, GLFW_DONT_CARE);
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    theme::load_fonts();
    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init("#version 150");

    GLFWimage icon{};
    Textures textures{
        .logo = static_cast<ImTextureID>(upload(mammoth::assets::kLogo, &icon)),
        .logo_white = static_cast<ImTextureID>(upload(mammoth::assets::kLogoWhite)),
    };
    if (icon.pixels != nullptr) {
        // macOS takes the icon from the bundle and ignores this
        glfwSetWindowIcon(window, 1, &icon);
        stbi_image_free(icon.pixels);
    }

    auto app = std::make_unique<App>(textures);
    running = app.get();
    theme::apply(app->wants_dark());
    glfwSetDropCallback(window, &dropped);

    // idle, the window wakes four times a second for the game's state; input and animations draw at full rate
    double active_until = 0;
    while (glfwWindowShouldClose(window) == GLFW_FALSE) {
        if (glfwGetTime() < active_until) {
            glfwPollEvents();
        } else {
            glfwWaitEventsTimeout(0.25);
        }
        if (glfwGetWindowAttrib(window, GLFW_ICONIFIED) != 0) {
            continue;
        }
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();
        app->frame();
        ImGui::Render();
        if (widgets::take_animating() || ImGui::IsAnyItemActive() || io.MouseDelta.x != 0 || io.MouseDelta.y != 0 ||
            io.InputQueueCharacters.Size > 0 || io.MouseWheel != 0) {
            active_until = glfwGetTime() + 0.5;
        }
        int width = 0;
        int height = 0;
        glfwGetFramebufferSize(window, &width, &height);
        glViewport(0, 0, width, height);
        const ImVec4 background = theme::vec(theme::palette().background);
        glClearColor(background.x, background.y, background.z, 1);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        glfwSwapBuffers(window);
    }

    running = nullptr;
    app.reset();
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}
