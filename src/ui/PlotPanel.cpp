#include "PlotPanel.h"

#include "AppState.h"
#include "SpectralHelpers.h"
#include "core/PlanckModel.h"

#include <imgui.h>
#include <implot.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

namespace {

struct SemanticStyle {
    ImVec4 textColor;
    ImU32 cellBgColor;
};

struct PlotFitBounds {
    double xMin = 0.0;
    double xMax = 3000.0;
    double yMin = 0.0;
    double yMax = 1.0;
};

std::vector<double> wavelengthsInNanometers(const Spectrum& spectrum)
{
    std::vector<double> values;
    values.reserve(spectrum.wavelengths.size());
    for (double wavelength : spectrum.wavelengths) {
        values.push_back(wavelength * 1.0e9);
    }
    return values;
}

void plotCurve(
    const char* label,
    const std::vector<double>& wavelengthsNm,
    const std::vector<double>& exitances)
{
    const int count = static_cast<int>(std::min(wavelengthsNm.size(), exitances.size()));
    if (count > 0) {
        ImPlot::PlotLine(label, wavelengthsNm.data(), exitances.data(), count);
    }
}

ImU32 wavelengthToRainbowColor(double lambdaNm, unsigned char alpha)
{
    double r = 0.0;
    double g = 0.0;
    double b = 0.0;

    if (lambdaNm >= 380.0 && lambdaNm < 440.0) {
        r = -(lambdaNm - 440.0) / (440.0 - 380.0);
        b = 1.0;
    } else if (lambdaNm >= 440.0 && lambdaNm < 490.0) {
        g = (lambdaNm - 440.0) / (490.0 - 440.0);
        b = 1.0;
    } else if (lambdaNm >= 490.0 && lambdaNm < 510.0) {
        g = 1.0;
        b = -(lambdaNm - 510.0) / (510.0 - 490.0);
    } else if (lambdaNm >= 510.0 && lambdaNm < 580.0) {
        r = (lambdaNm - 510.0) / (580.0 - 510.0);
        g = 1.0;
    } else if (lambdaNm >= 580.0 && lambdaNm < 645.0) {
        r = 1.0;
        g = -(lambdaNm - 645.0) / (645.0 - 580.0);
    } else if (lambdaNm >= 645.0 && lambdaNm <= 780.0) {
        r = 1.0;
    }

    double intensity = 1.0;
    if (lambdaNm < 420.0) {
        intensity = 0.45 + 0.55 * (lambdaNm - 380.0) / (420.0 - 380.0);
    } else if (lambdaNm > 700.0) {
        intensity = 0.45 + 0.55 * (780.0 - lambdaNm) / (780.0 - 700.0);
    }

    const auto toByte = [intensity](double channel) {
        return static_cast<unsigned char>(
            std::clamp(channel * intensity * 255.0, 0.0, 255.0));
    };

    return IM_COL32(toByte(r), toByte(g), toByte(b), alpha);
}

void drawDashedVerticalLine(
    ImDrawList* drawList,
    float xPx,
    float yTopPx,
    float yBottomPx,
    ImU32 color)
{
    constexpr float dashLen = 6.0f;
    constexpr float gapLen = 4.0f;
    for (float y = yTopPx; y < yBottomPx; y += dashLen + gapLen) {
        const float yEnd = std::min(y + dashLen, yBottomPx);
        drawList->AddLine(ImVec2(xPx, y), ImVec2(xPx, yEnd), color, 1.5f);
    }
}

double envelopeExitanceAt(
    double wavelengthNm,
    const std::vector<double>& temperaturesKelvin)
{
    const double wavelengthMeters = wavelengthNm * 1.0e-9;
    double best = 0.0;
    for (double temperature : temperaturesKelvin) {
        best = std::max(best, PlanckModel::planck(wavelengthMeters, temperature));
    }
    return best;
}

PlotFitBounds computeFitBounds(
    const Spectrum& spectrum,
    const Spectrum* rayleighJeans,
    const Spectrum* wienApproximation,
    const AppState& state)
{
    PlotFitBounds bounds;
    double minX = state.minWavelengthNm;
    double maxX = state.maxWavelengthNm;
    double maxY = 0.0;

    if (!spectrum.wavelengths.empty()) {
        minX = spectrum.wavelengths.front() * 1.0e9;
        maxX = spectrum.wavelengths.back() * 1.0e9;
        for (double val : spectrum.exitances) {
            maxY = std::max(maxY, val);
        }
    }

    for (const auto& pinned : state.pinnedCurves) {
        if (!pinned.visible || pinned.wavelengthsNm.empty()) {
            continue;
        }
        minX = std::min(minX, pinned.wavelengthsNm.front());
        maxX = std::max(maxX, pinned.wavelengthsNm.back());
        for (double val : pinned.exitances) {
            maxY = std::max(maxY, val);
        }
    }

    // Include Rayleigh-Jeans / Wien in fit only when inspecting a single curve (not Multi-Temp Overlay)
    if (state.pinnedCurves.empty()) {
        if (rayleighJeans != nullptr) {
            for (double val : rayleighJeans->exitances) {
                if (std::isfinite(val)) {
                    maxY = std::max(maxY, val);
                }
            }
        }
        if (wienApproximation != nullptr) {
            for (double val : wienApproximation->exitances) {
                if (std::isfinite(val)) {
                    maxY = std::max(maxY, val);
                }
            }
        }
    }

    bounds.xMin = (minX <= 150.0 && maxX >= 1000.0) ? 0.0 : std::max(0.0, minX);
    bounds.xMax = std::max(bounds.xMin + 1.0, maxX);
    bounds.yMin = 0.0;
    bounds.yMax = (maxY > 0.0 ? maxY : 1.0) * 1.15;
    return bounds;
}

void renderSpectrumUnderlayFill(
    const Spectrum& spectrum,
    const AppState& state)
{
    std::vector<double> visibleTemps;
    visibleTemps.push_back(spectrum.temperatureKelvin);
    for (const auto& pinned : state.pinnedCurves) {
        if (pinned.visible) {
            visibleTemps.push_back(pinned.temperatureKelvin);
        }
    }

    const ImPlotRect lims = ImPlot::GetPlotLimits();
    const double viewMinX = std::max(1.0, lims.X.Min);
    const double viewMaxX = lims.X.Max;
    if (viewMaxX <= viewMinX) {
        return;
    }

    ImDrawList* drawList = ImPlot::GetPlotDrawList();
    ImPlot::PushPlotClipRect();

    // Subtle shaded envelope under the curves (except when Rayleigh-Jeans compresses Planck scale)
    if (!(state.showRJ && state.pinnedCurves.empty())) {
        constexpr int fillSamples = 120;
        const double step = (viewMaxX - viewMinX) / static_cast<double>(fillSamples);
        for (int i = 0; i < fillSamples; ++i) {
            const double w0 = viewMinX + static_cast<double>(i) * step;
            const double w1 = w0 + step;
            const double y0 = envelopeExitanceAt(w0, visibleTemps);
            const double y1 = envelopeExitanceAt(w1, visibleTemps);
            const ImVec2 p0Bot = ImPlot::PlotToPixels(w0, 0.0);
            const ImVec2 p0Top = ImPlot::PlotToPixels(w0, y0);
            const ImVec2 p1Top = ImPlot::PlotToPixels(w1, y1);
            const ImVec2 p1Bot = ImPlot::PlotToPixels(w1, 0.0);
            drawList->AddQuadFilled(p0Bot, p0Top, p1Top, p1Bot, IM_COL32(150, 165, 190, 32));
        }

        // Visible spectrum rainbow fill (380-780 nm) directly under the curve envelope
        if (state.showVisibleBand && viewMinX <= 780.0 && viewMaxX >= 380.0) {
            const double visStart = std::max(380.0, viewMinX);
            const double visEnd = std::min(780.0, viewMaxX);
            if (visEnd > visStart) {
                constexpr int rainbowSlices = 60;
                const double visStep = (visEnd - visStart) / static_cast<double>(rainbowSlices);
                for (int i = 0; i < rainbowSlices; ++i) {
                    const double w0 = visStart + static_cast<double>(i) * visStep;
                    const double w1 = w0 + visStep;
                    const double y0 = envelopeExitanceAt(w0, visibleTemps);
                    const double y1 = envelopeExitanceAt(w1, visibleTemps);
                    const ImVec2 p0Bot = ImPlot::PlotToPixels(w0, 0.0);
                    const ImVec2 p0Top = ImPlot::PlotToPixels(w0, y0);
                    const ImVec2 p1Top = ImPlot::PlotToPixels(w1, y1);
                    const ImVec2 p1Bot = ImPlot::PlotToPixels(w1, 0.0);
                    drawList->AddQuadFilled(
                        p0Bot,
                        p0Top,
                        p1Top,
                        p1Bot,
                        wavelengthToRainbowColor(0.5 * (w0 + w1), 165));
                }
            }
        }
    }

    // Dashed vertical boundary markers at 380 nm & 780 nm and spectral region labels
    if (state.showVisibleBand && lims.X.Min <= 780.0 && lims.X.Max >= 380.0) {
        const ImVec2 plotPos = ImPlot::GetPlotPos();
        const ImVec2 plotSize = ImPlot::GetPlotSize();
        const float yTopPx = plotPos.y;
        const float yBottomPx = plotPos.y + plotSize.y;
        const float x380Px = ImPlot::PlotToPixels(380.0, 0.0).x;
        const float x780Px = ImPlot::PlotToPixels(780.0, 0.0).x;
        const ImU32 lineColor = IM_COL32(220, 225, 235, 130);

        if (x380Px >= plotPos.x && x380Px <= plotPos.x + plotSize.x) {
            drawDashedVerticalLine(drawList, x380Px, yTopPx, yBottomPx, lineColor);
        }
        if (x780Px >= plotPos.x && x780Px <= plotPos.x + plotSize.x) {
            drawDashedVerticalLine(drawList, x780Px, yTopPx, yBottomPx, lineColor);
        }

        const float labelY = yTopPx + 6.0f;
        const ImU32 labelColor = IM_COL32(230, 235, 245, 200);
        if (x380Px - plotPos.x > 55.0f) {
            drawList->AddText(ImVec2(x380Px - 44.0f, labelY), labelColor, "<- UV");
        }
        if (x780Px - x380Px > 55.0f) {
            const float centerVis = 0.5f * (x380Px + x780Px);
            const ImVec2 textSize = ImGui::CalcTextSize("Visible");
            drawList->AddText(ImVec2(centerVis - 0.5f * textSize.x, labelY), labelColor, "Visible");
        }
        if ((plotPos.x + plotSize.x) - x780Px > 95.0f) {
            drawList->AddText(ImVec2(x780Px + 8.0f, labelY), labelColor, "Infrared ->");
        }
    }

    ImPlot::PopPlotClipRect();
}

void renderWienPeaksAndLocus(
    const Spectrum& spectrum,
    const AppState& state)
{
    if (!state.showWienPeaks) {
        return;
    }

    std::vector<double> peakXs;
    std::vector<double> peakYs;
    std::vector<double> curveTemps;
    std::vector<std::string> labels;

    auto addPeakPoint = [&](double tempK, double peakNm, double peakY) {
        peakXs.push_back(peakNm);
        peakYs.push_back(peakY);
        curveTemps.push_back(tempK);
        char buf[64];
        std::snprintf(
            buf,
            sizeof(buf),
            "%s (%.0f nm)",
            SpectralHelpers::formatTemperature(tempK).c_str(),
            peakNm);
        labels.emplace_back(buf);
    };

    addPeakPoint(
        state.temperature,
        state.activePeakWavelengthNm,
        state.activePeakExitance);

    for (const auto& pinned : state.pinnedCurves) {
        if (!pinned.visible) {
            continue;
        }
        const bool sameAsActive =
            std::abs(pinned.temperatureKelvin - state.temperature) < 1.0e-3;
        if (sameAsActive) {
            continue;
        }
        addPeakPoint(
            pinned.temperatureKelvin,
            pinned.peakWavelengthNm,
            pinned.peakExitance);
    }

    const auto [minIt, maxIt] = std::minmax_element(curveTemps.begin(), curveTemps.end());
    if (curveTemps.size() >= 2 && *maxIt > *minIt * 1.001) {
        constexpr int locusSteps = 80;
        std::vector<double> locusX;
        std::vector<double> locusY;
        locusX.reserve(locusSteps);
        locusY.reserve(locusSteps);

        const double logMinT = std::log(*minIt);
        const double logMaxT = std::log(*maxIt);
        for (int i = 0; i < locusSteps; ++i) {
            const double frac = static_cast<double>(i) / static_cast<double>(locusSteps - 1);
            const double t = std::exp(logMinT + frac * (logMaxT - logMinT));
            const double peakM = PlanckModel::wienPeak(t);
            locusX.push_back(peakM * 1.0e9);
            locusY.push_back(PlanckModel::planck(peakM, t));
        }

        ImPlot::SetNextLineStyle(ImVec4(0.18f, 0.55f, 0.98f, 0.95f), 2.5f);
        ImPlot::PlotLine(
            "Wien Shift Locus",
            locusX.data(),
            locusY.data(),
            locusSteps);
    }

    ImPlot::SetNextMarkerStyle(
        ImPlotMarker_Circle,
        6.5f,
        ImVec4(0.18f, 0.58f, 1.00f, 1.0f),
        1.5f,
        ImVec4(1.0f, 1.0f, 1.0f, 1.0f));
    ImPlot::PlotScatter(
        "lambda_max (Wien Peak)",
        peakXs.data(),
        peakYs.data(),
        static_cast<int>(peakXs.size()));

    if (curveTemps.size() >= 2) {
        for (std::size_t i = 0; i < peakXs.size(); ++i) {
            ImPlot::PlotText(
                labels[i].c_str(),
                peakXs[i],
                peakYs[i],
                ImVec2(48.0f, -10.0f));
        }
    }
}

void renderReferencePlanckCell(double planckVal)
{
    ImGui::TableSetBgColor(
        ImGuiTableBgTarget_CellBg,
        IM_COL32(30, 95, 130, 55));
    ImGui::TextColored(
        ImVec4(0.45f, 0.88f, 1.00f, 1.0f),
        "%.2e",
        planckVal);
}

void renderSemanticApproximationCell(
    double modelVal,
    double planckVal,
    bool allowDivergeLabel)
{
    constexpr SemanticStyle kAccurate{
        ImVec4(0.30f, 0.92f, 0.45f, 1.0f),
        IM_COL32(30, 150, 65, 55)
    };
    constexpr SemanticStyle kTransition{
        ImVec4(1.00f, 0.80f, 0.25f, 1.0f),
        IM_COL32(180, 130, 20, 55)
    };
    constexpr SemanticStyle kFailure{
        ImVec4(1.00f, 0.35f, 0.35f, 1.0f),
        IM_COL32(180, 35, 35, 65)
    };

    if (!std::isfinite(modelVal) ||
        (allowDivergeLabel && (planckVal <= 1.0e-300 || modelVal > planckVal * 50.0))) {
        ImGui::TableSetBgColor(ImGuiTableBgTarget_CellBg, kFailure.cellBgColor);
        ImGui::TextColored(kFailure.textColor, "%.2e (DIVERGES!)", modelVal);
        return;
    }

    if (planckVal <= 1.0e-300) {
        ImGui::TextColored(ImVec4(0.70f, 0.70f, 0.75f, 1.0f), "%.2e (N/A)", modelVal);
        return;
    }

    const double errPct = ((modelVal - planckVal) / planckVal) * 100.0;
    const double absErrPct = std::abs(errPct);

    const SemanticStyle& style = (absErrPct <= 10.0)
        ? kAccurate
        : (absErrPct <= 50.0 ? kTransition : kFailure);

    ImGui::TableSetBgColor(ImGuiTableBgTarget_CellBg, style.cellBgColor);
    if (absErrPct < 0.05) {
        ImGui::TextColored(style.textColor, "%.2e (~0%%)", modelVal);
    } else if (absErrPct < 10.0) {
        ImGui::TextColored(style.textColor, "%.2e (%+.1f%%)", modelVal, errPct);
    } else {
        ImGui::TextColored(style.textColor, "%.2e (%+.0f%%)", modelVal, errPct);
    }
}

void renderCatastropheWindow(const AppState& state)
{
    if (!state.showClassicalComparison) {
        return;
    }

    ImGui::Begin(
        "Classical vs Quantum: The Ultraviolet Catastrophe",
        nullptr,
        ImGuiWindowFlags_AlwaysAutoResize);
    ImGui::TextColored(
        ImVec4(0.45f, 0.88f, 1.00f, 1.0f),
        "Historical & Mathematical Analysis at T = %.1f K",
        state.temperature);
    ImGui::Separator();
    ImGui::TextWrapped(
        "Classical mechanics (Equipartition Theorem) predicted Rayleigh-Jeans spectral exitance "
        "proportional to 1/lambda^4, diverging to infinity as lambda -> 0 (The Ultraviolet Catastrophe). "
        "Wien's approximation matched UV well but deviated at long wavelengths. "
        "Max Planck resolved both failures in 1900 with quantized energy E = h*nu.");
    ImGui::Spacing();

    if (ImGui::BeginTable(
            "CatastropheTable",
            5,
            ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg)) {
        ImGui::TableSetupColumn("Wavelength");
        ImGui::TableSetupColumn("Spectral Region");
        ImGui::TableSetupColumn("Planck (Quantum)");
        ImGui::TableSetupColumn("Rayleigh-Jeans");
        ImGui::TableSetupColumn("Wien Approx");
        ImGui::TableHeadersRow();

        struct SamplePoint {
            double lambdaNm;
            const char* region;
        };
        constexpr SamplePoint points[] = {
            { 100.0,   "Deep UV" },
            { 250.0,   "Near UV" },
            { 500.0,   "Visible Green" },
            { 1000.0,  "Near IR" },
            { 2500.0,  "Short-Wave IR" },
            { 5000.0,  "Mid IR" },
            { 20000.0, "Far IR" }
        };

        for (const auto& pt : points) {
            const double lambdaM = pt.lambdaNm * 1.0e-9;
            const double planckVal = PlanckModel::planck(lambdaM, state.temperature);
            const double rjVal = PlanckModel::rayleighJeans(lambdaM, state.temperature);
            const double wienVal = PlanckModel::wienApproximation(lambdaM, state.temperature);

            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::Text("%.0f nm", pt.lambdaNm);

            ImGui::TableNextColumn();
            ImGui::TextUnformatted(pt.region);

            ImGui::TableNextColumn();
            renderReferencePlanckCell(planckVal);

            ImGui::TableNextColumn();
            renderSemanticApproximationCell(rjVal, planckVal, true);

            ImGui::TableNextColumn();
            renderSemanticApproximationCell(wienVal, planckVal, false);
        }
        ImGui::EndTable();
    }

    ImGui::Spacing();
    ImGui::TextColored(ImVec4(0.30f, 0.92f, 0.45f, 1.0f), "Green: |err| <= 10%% (Accurate)");
    ImGui::SameLine();
    ImGui::TextDisabled("|");
    ImGui::SameLine();
    ImGui::TextColored(ImVec4(1.00f, 0.80f, 0.25f, 1.0f), "Amber: 10%% < |err| <= 50%% (Transition)");
    ImGui::SameLine();
    ImGui::TextDisabled("|");
    ImGui::SameLine();
    ImGui::TextColored(ImVec4(1.00f, 0.35f, 0.35f, 1.0f), "Red: |err| > 50%% / Diverges (Failure)");

    ImGui::End();
}

} // namespace

void PlotPanel::render(
    const Spectrum& spectrum,
    const Spectrum* rayleighJeans,
    const Spectrum* wienApproximation,
    const AppState& state)
{
    ImGui::Begin("Radiation Spectrum");

    static bool wasPlotHovered = false;
    const bool doubleClicked =
        wasPlotHovered && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left);

    if (state.requestPlotFit || doubleClicked) {
        const PlotFitBounds bounds = computeFitBounds(
            spectrum, rayleighJeans, wienApproximation, state);
        ImPlot::SetNextAxesLimits(
            bounds.xMin,
            bounds.xMax,
            bounds.yMin,
            bounds.yMax,
            ImPlotCond_Always);
        state.requestPlotFit = false;
    }

    if (ImPlot::BeginPlot(
            "Blackbody Spectrum",
            ImVec2(-1, -1),
            ImPlotFlags_NoMenus)) {
        ImPlot::SetupAxis(ImAxis_X1, "Wavelength (nm)");
        ImPlot::SetupAxis(ImAxis_Y1, "Spectral Exitance (W/m^3)");
        ImPlot::SetupLegend(ImPlotLocation_NorthEast);
        ImPlot::SetupFinish();

        wasPlotHovered = ImPlot::IsPlotHovered();

        renderSpectrumUnderlayFill(spectrum, state);

        if (state.showVisibleBand) {
            ImPlot::SetNextLineStyle(ImVec4(0.85f, 0.85f, 0.90f, 0.70f));
            ImPlot::PlotDummy("Visible Band (380-780nm)");
        }

        const std::vector<double> wavelengthsNm = wavelengthsInNanometers(spectrum);
        ImPlot::SetNextLineStyle(ImVec4(0.95f, 0.97f, 1.00f, 1.0f), 2.2f);
        plotCurve("Planck (Quantum)", wavelengthsNm, spectrum.exitances);

        if (rayleighJeans != nullptr) {
            ImPlot::SetNextLineStyle(ImVec4(1.00f, 0.40f, 0.35f, 0.95f), 2.0f);
            plotCurve(
                "Rayleigh-Jeans (Classical)",
                wavelengthsInNanometers(*rayleighJeans),
                rayleighJeans->exitances);
        }

        if (wienApproximation != nullptr) {
            ImPlot::SetNextLineStyle(ImVec4(1.00f, 0.78f, 0.28f, 0.95f), 2.0f);
            plotCurve(
                "Wien Approx (Short-lambda)",
                wavelengthsInNanometers(*wienApproximation),
                wienApproximation->exitances);
        }

        for (const auto& pinned : state.pinnedCurves) {
            if (!pinned.visible || pinned.wavelengthsNm.empty()) {
                continue;
            }
            ImPlot::SetNextLineStyle(IMPLOT_AUTO_COL, 2.0f);
            plotCurve(
                pinned.name.c_str(),
                pinned.wavelengthsNm,
                pinned.exitances);
        }

        renderWienPeaksAndLocus(spectrum, state);

        ImPlot::EndPlot();
    } else {
        wasPlotHovered = false;
    }

    ImGui::End();
    renderCatastropheWindow(state);
}
