#include "App.h"

#include "ControlPanel.h"
#include "PlotPanel.h"
#include "ColorSwatch.h"
#include "SpectralHelpers.h"

#include "core/ColorConverter.h"
#include "core/PlanckModel.h"
#include "core/Spectrum.h"
#include "core/TemperatureEstimator.h"
#include "data/Exporter.h"

#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <imgui.h>
#include <backends/imgui_impl_glfw.h>
#include <backends/imgui_impl_opengl3.h>
#include <implot.h>

#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace {

void framebufferSizeCallback(GLFWwindow*, int width, int height)
{
    glViewport(0, 0, width, height);
}

std::filesystem::path resolveCieTablePath()
{
    const std::filesystem::path primary(BLACKBODY_CIE_TABLE);
    if (std::filesystem::exists(primary)) {
        return primary;
    }
    return std::filesystem::path(BLACKBODY_CIE_TABLE_FALLBACK);
}

Spectrum generateApproximation(
    const Spectrum& spectrum,
    double (*modelFn)(double, double))
{
    Spectrum approximation = spectrum;
    approximation.exitances.clear();
    approximation.exitances.reserve(spectrum.wavelengths.size());
    for (double wavelength : spectrum.wavelengths) {
        approximation.exitances.push_back(
            modelFn(wavelength, spectrum.temperatureKelvin));
    }
    return approximation;
}

RGB computeOpticalColor(
    double temperatureKelvin,
    const std::filesystem::path& cieTablePath)
{
    const Spectrum opticalBand = SpectrumGenerator::generate(
        temperatureKelvin,
        380.0e-9,
        780.0e-9,
        401);
    return ColorConverter::spectrumToRGB(opticalBand, cieTablePath);
}

void updateActiveWienPeak(AppState& state)
{
    const double peakMeters = PlanckModel::wienPeak(state.temperature);
    state.activePeakWavelengthNm = peakMeters * 1.0e9;
    state.activePeakExitance = PlanckModel::planck(peakMeters, state.temperature);
}

} // namespace

App::App()
{
    glfwSetErrorCallback([](int, const char* description) {
        if (description != nullptr) {
            std::cerr << "GLFW error: " << description << '\n';
        }
    });

    if (glfwInit() != GLFW_TRUE) {
        throw std::runtime_error("Could not initialize GLFW");
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    window_ = glfwCreateWindow(
        1280,
        720,
        "Blackbody Simulation V1.5 - Seminar Prototype",
        nullptr,
        nullptr);
    if (window_ == nullptr) {
        throw std::runtime_error("Could not create GLFW window");
    }

    glfwMakeContextCurrent(window_);
    glfwSwapInterval(1);
    glfwSetFramebufferSizeCallback(window_, framebufferSizeCallback);

    if (!gladLoadGLLoader(
            reinterpret_cast<GLADloadproc>(glfwGetProcAddress))) {
        throw std::runtime_error("Could not initialize GLAD");
    }

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImPlot::CreateContext();
    ImGui::StyleColorsDark();

    ImGui_ImplGlfw_InitForOpenGL(window_, true);
    ImGui_ImplOpenGL3_Init("#version 330");
}

App::~App()
{
    if (window_ == nullptr) {
        return;
    }

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImPlot::DestroyContext();
    ImGui::DestroyContext();

    glfwDestroyWindow(window_);
    glfwTerminate();
}

void App::run()
{
    AppState state;
    const std::filesystem::path cieTablePath = resolveCieTablePath();

    Spectrum spectrum = SpectrumGenerator::generate(
        state.temperature,
        state.minWavelengthNm * 1.0e-9,
        state.maxWavelengthNm * 1.0e-9,
        static_cast<std::size_t>(state.wavelengthSamples));
    updateActiveWienPeak(state);

    double lastTemperature = state.temperature;
    double lastMinWavelength = state.minWavelengthNm;
    double lastMaxWavelength = state.maxWavelengthNm;

    Spectrum rayleighJeans;
    bool rayleighJeansValid = false;
    Spectrum wienApproximation;
    bool wienValid = false;

    RGB currentColor = computeOpticalColor(state.temperature, cieTablePath);
    std::string exportMessage;
    double lastFrameTime = glfwGetTime();

    while (!glfwWindowShouldClose(window_)) {
        glfwPollEvents();

        const double currentFrameTime = glfwGetTime();
        const double deltaTime = currentFrameTime - lastFrameTime;
        lastFrameTime = currentFrameTime;

        if (state.isAnimating) {
            state.temperature +=
                static_cast<double>(state.animDirection) * state.animationSpeed * deltaTime;
            if (state.temperature >= state.animMaxT) {
                state.temperature = state.animMaxT;
                state.animDirection = -1;
            } else if (state.temperature <= state.animMinT) {
                state.temperature = state.animMinT;
                state.animDirection = 1;
            }
        }

        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        const ControlPanel::Actions actions = ControlPanel::render(state);
        if (actions.fitPlot) {
            state.requestPlotFit = true;
        }

        if (actions.pinCurrentCurve) {
            PinnedCurve pinned;
            pinned.temperatureKelvin = state.temperature;
            pinned.peakWavelengthNm = state.activePeakWavelengthNm;
            pinned.peakExitance = state.activePeakExitance;
            pinned.name = "T = " + SpectralHelpers::formatTemperature(state.temperature);
            pinned.wavelengthsNm.reserve(spectrum.wavelengths.size());
            for (double wavelength : spectrum.wavelengths) {
                pinned.wavelengthsNm.push_back(wavelength * 1.0e9);
            }
            pinned.exitances = spectrum.exitances;
            pinned.visible = true;
            state.pinnedCurves.push_back(std::move(pinned));
        }
        if (actions.clearPinnedCurves) {
            state.pinnedCurves.clear();
        }

        if (actions.wavelengthRangeChanged ||
            state.temperature != lastTemperature ||
            state.minWavelengthNm != lastMinWavelength ||
            state.maxWavelengthNm != lastMaxWavelength) {
            spectrum = SpectrumGenerator::generate(
                state.temperature,
                state.minWavelengthNm * 1.0e-9,
                state.maxWavelengthNm * 1.0e-9,
                static_cast<std::size_t>(state.wavelengthSamples));

            if (state.temperature != lastTemperature) {
                updateActiveWienPeak(state);
                currentColor = computeOpticalColor(state.temperature, cieTablePath);
            }

            lastTemperature = state.temperature;
            lastMinWavelength = state.minWavelengthNm;
            lastMaxWavelength = state.maxWavelengthNm;
        }

        if (state.showRJ) {
            rayleighJeans = generateApproximation(spectrum, PlanckModel::rayleighJeans);
            rayleighJeansValid = true;
        } else {
            rayleighJeansValid = false;
        }

        if (state.showWien) {
            wienApproximation = generateApproximation(spectrum, PlanckModel::wienApproximation);
            wienValid = true;
        } else {
            wienValid = false;
        }

        if (actions.estimateTemperature) {
            const TemperatureEstimate estimate =
                TemperatureEstimator::planckFit(spectrum);
            state.hasTemperatureEstimate = true;
            state.estimateSucceeded =
                estimate.status == TemperatureFitStatus::Ok;
            if (state.estimateSucceeded) {
                state.estimatedTemperature = estimate.temperatureKelvin;
                state.temperatureUncertainty = estimate.uncertaintyKelvin;
                state.estimatedEmissivity = estimate.emissivity;
                state.fitRmsResidual = estimate.rmsResidual;
            }
        }
        if (actions.exportCSV) {
            try {
                const std::filesystem::path outPath =
                    std::filesystem::absolute("blackbody_spectrum.csv");
                Exporter::toCSV(spectrum, outPath);
                exportMessage = "Saved: " + outPath.string();
            } catch (const std::exception& error) {
                exportMessage = std::string("Export failed: ") + error.what();
                std::cerr << exportMessage << '\n';
            }
        }

        PlotPanel::render(
            spectrum,
            rayleighJeansValid ? &rayleighJeans : nullptr,
            wienValid ? &wienApproximation : nullptr,
            state);
        ColorSwatch::render(currentColor);

        if (!exportMessage.empty()) {
            ImGui::Begin(
                "Export",
                nullptr,
                ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoCollapse);
            ImGui::TextUnformatted(exportMessage.c_str());
            if (ImGui::Button("OK")) {
                exportMessage.clear();
            }
            ImGui::End();
        }

        ImGui::Render();
        int displayWidth = 0;
        int displayHeight = 0;
        glfwGetFramebufferSize(window_, &displayWidth, &displayHeight);
        glViewport(0, 0, displayWidth, displayHeight);
        glClearColor(0.08f, 0.08f, 0.10f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

        if (actions.exportPNG) {
            try {
                std::vector<unsigned char> pixels(
                    static_cast<std::size_t>(displayWidth) *
                    static_cast<std::size_t>(displayHeight) * 4);
                glPixelStorei(GL_PACK_ALIGNMENT, 1);
                glReadPixels(
                    0,
                    0,
                    displayWidth,
                    displayHeight,
                    GL_RGBA,
                    GL_UNSIGNED_BYTE,
                    pixels.data());
                const std::filesystem::path outPath =
                    std::filesystem::absolute("blackbody_plot.png");
                Exporter::toPNG(outPath, displayWidth, displayHeight, pixels);
                exportMessage = "Saved: " + outPath.string();
            } catch (const std::exception& error) {
                exportMessage = std::string("Export failed: ") + error.what();
                std::cerr << exportMessage << '\n';
            }
        }

        glfwSwapBuffers(window_);
    }
}
