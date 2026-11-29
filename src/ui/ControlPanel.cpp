#include "ControlPanel.h"

#include "AppState.h"
#include "SpectralHelpers.h"
#include "core/Constants.h"
#include "data/StarCatalog.h"

#include <imgui.h>

#include <algorithm>

ControlPanel::Actions ControlPanel::render(AppState& state)
{
    Actions actions;
    ImGui::Begin("Controls");

    // 1. Presets
    if (ImGui::CollapsingHeader("Celestial & Thermal Presets", ImGuiTreeNodeFlags_DefaultOpen)) {
        const auto& stars = StarCatalog::stars();
        const Preset& currentPreset = stars[state.selectedStar];
        if (ImGui::BeginCombo("Presets", currentPreset.name.data())) {
            for (std::size_t index = 0; index < stars.size(); ++index) {
                const bool selected = state.selectedStar == static_cast<int>(index);
                if (ImGui::Selectable(stars[index].name.data(), selected)) {
                    state.selectedStar = static_cast<int>(index);
                    state.temperature = stars[index].temperatureKelvin;
                    state.isAnimating = false;

                    if (stars[index].temperatureKelvin < 10.0) {
                        state.minWavelengthNm = 50000.0;    // 0.05 mm
                        state.maxWavelengthNm = 10000000.0; // 10.0 mm
                        actions.wavelengthRangeChanged = true;
                    } else if (state.maxWavelengthNm > 500000.0) {
                        state.minWavelengthNm = 100.0;
                        state.maxWavelengthNm = 3000.0;
                        actions.wavelengthRangeChanged = true;
                    }
                    actions.fitPlot = true;
                }
                if (selected) {
                    ImGui::SetItemDefaultFocus();
                }
            }
            ImGui::EndCombo();
        }
        if (!currentPreset.description.empty()) {
            ImGui::TextDisabled("%s", currentPreset.description.data());
        }
    }

    // 2. Temperature & Animation
    if (ImGui::CollapsingHeader("Temperature & Animation", ImGuiTreeNodeFlags_DefaultOpen)) {
        double manualTemperature = state.temperature;
        if (ImGui::InputDouble(
                "Temperature (K)",
                &manualTemperature,
                50.0,
                500.0,
                "%.1f")) {
            state.temperature = std::clamp(manualTemperature, 1.0, 50000.0);
        }
        float sliderTemperature = static_cast<float>(state.temperature);
        if (ImGui::SliderFloat(
                "Quick Slider",
                &sliderTemperature,
                100.0f,
                30000.0f,
                "%.0f K")) {
            state.temperature = static_cast<double>(sliderTemperature);
        }

        if (state.isAnimating) {
            if (ImGui::Button("Pause Animation ||")) {
                state.isAnimating = false;
            }
        } else {
            if (ImGui::Button("Animate Heating/Cooling >")) {
                state.isAnimating = true;
            }
        }
        ImGui::SameLine();
        float animSpeed = static_cast<float>(state.animationSpeed);
        if (ImGui::SliderFloat("Speed (K/s)", &animSpeed, 50.0f, 2500.0f, "%.0f K/s")) {
            state.animationSpeed = static_cast<double>(animSpeed);
        }
    }

    // 3. Wien's Displacement Law (lambda_max = b / T)
    if (ImGui::CollapsingHeader("Wien's Displacement Law (lambda_max)", ImGuiTreeNodeFlags_DefaultOpen)) {
        const std::string peakStr = SpectralHelpers::formatWavelength(state.activePeakWavelengthNm);
        const char* band = SpectralHelpers::classifyBand(state.activePeakWavelengthNm);
        ImGui::TextColored(
            ImVec4(0.45f, 0.88f, 1.00f, 1.0f),
            "lambda_max = b / T = %s  [%s]",
            peakStr.c_str(),
            band);
        ImGui::TextDisabled(
            "Constant b = %.3e m*K  |  Peak M = %.3e W/m^3",
            Constants::wien,
            state.activePeakExitance);
        ImGui::Checkbox("Show lambda_max peak dots & Wien locus on plot", &state.showWienPeaks);
    }

    // 4. Wavelength Domain
    if (ImGui::CollapsingHeader("Wavelength Domain (Spectral Window)", ImGuiTreeNodeFlags_DefaultOpen)) {
        bool rangeChanged = false;
        double minNm = state.minWavelengthNm;
        double maxNm = state.maxWavelengthNm;

        if (ImGui::InputDouble("Min lambda (nm)", &minNm, 10.0, 100.0, "%.1f")) {
            minNm = std::max(0.1, minNm);
            if (minNm < maxNm) {
                state.minWavelengthNm = minNm;
                rangeChanged = true;
            }
        }
        if (ImGui::InputDouble("Max lambda (nm)", &maxNm, 50.0, 500.0, "%.1f")) {
            if (maxNm > minNm) {
                state.maxWavelengthNm = maxNm;
                rangeChanged = true;
            }
        }

        ImGui::TextDisabled("Quick Ranges:");
        if (ImGui::SmallButton("UV-Vis-NIR (100-3000nm)")) {
            state.minWavelengthNm = 100.0;
            state.maxWavelengthNm = 3000.0;
            rangeChanged = true;
        }
        ImGui::SameLine();
        if (ImGui::SmallButton("Visible (380-780nm)")) {
            state.minWavelengthNm = 380.0;
            state.maxWavelengthNm = 780.0;
            rangeChanged = true;
        }
        ImGui::SameLine();
        if (ImGui::SmallButton("Auto-Peak Window")) {
            const double peakNm = (Constants::wien / state.temperature) * 1.0e9;
            state.minWavelengthNm = std::max(1.0, peakNm * 0.1);
            state.maxWavelengthNm = peakNm * 5.0;
            rangeChanged = true;
        }

        if (rangeChanged) {
            actions.wavelengthRangeChanged = true;
            actions.fitPlot = true;
        }
    }

    // 5. Radiation Models & Ultraviolet Catastrophe
    if (ImGui::CollapsingHeader("Radiation Models & Catastrophe", ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::Checkbox("Show Rayleigh-Jeans (Classical 1/lambda^4)", &state.showRJ);
        ImGui::Checkbox("Show Wien Approximation (Short-lambda)", &state.showWien);
        ImGui::Checkbox("Ultraviolet Catastrophe Analysis Window", &state.showClassicalComparison);
        ImGui::Checkbox("Highlight visible band (380-780 nm)", &state.showVisibleBand);
    }

    // 6. Multi-Temperature Overlay
    if (ImGui::CollapsingHeader("Multi-Temperature Overlay", ImGuiTreeNodeFlags_DefaultOpen)) {
        if (ImGui::Button("Pin Current Curve")) {
            actions.pinCurrentCurve = true;
            actions.fitPlot = true;
        }
        ImGui::SameLine();
        if (ImGui::Button("Fit All Curves")) {
            actions.fitPlot = true;
        }
        ImGui::SameLine();
        if (ImGui::Button("Clear All") && !state.pinnedCurves.empty()) {
            actions.clearPinnedCurves = true;
            actions.fitPlot = true;
        }
        ImGui::TextDisabled("Tip: Double-click plot to auto-fit all visible curves.");

        if (ImGui::BeginTable(
                "OverlayComparisonTable",
                4,
                ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp)) {
            ImGui::TableSetupColumn("Curve");
            ImGui::TableSetupColumn("lambda_max");
            ImGui::TableSetupColumn("Band");
            ImGui::TableSetupColumn("Action");
            ImGui::TableHeadersRow();

            // Active temperature row
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::TextColored(
                ImVec4(0.45f, 0.88f, 1.00f, 1.0f),
                "Active: %s",
                SpectralHelpers::formatTemperature(state.temperature).c_str());
            ImGui::TableNextColumn();
            ImGui::TextUnformatted(
                SpectralHelpers::formatWavelength(state.activePeakWavelengthNm).c_str());
            ImGui::TableNextColumn();
            ImGui::TextUnformatted(
                SpectralHelpers::classifyBand(state.activePeakWavelengthNm));
            ImGui::TableNextColumn();
            ImGui::TextDisabled("Live");

            // Pinned comparison rows
            for (std::size_t i = 0; i < state.pinnedCurves.size(); ++i) {
                ImGui::PushID(static_cast<int>(i));
                ImGui::TableNextRow();

                ImGui::TableNextColumn();
                ImGui::Checkbox(state.pinnedCurves[i].name.c_str(), &state.pinnedCurves[i].visible);

                ImGui::TableNextColumn();
                ImGui::TextUnformatted(
                    SpectralHelpers::formatWavelength(state.pinnedCurves[i].peakWavelengthNm).c_str());

                ImGui::TableNextColumn();
                ImGui::TextUnformatted(
                    SpectralHelpers::classifyBand(state.pinnedCurves[i].peakWavelengthNm));

                ImGui::TableNextColumn();
                if (ImGui::SmallButton("Remove")) {
                    state.pinnedCurves.erase(
                        state.pinnedCurves.begin() + static_cast<std::ptrdiff_t>(i));
                    ImGui::PopID();
                    actions.fitPlot = true;
                    break;
                }
                ImGui::PopID();
            }
            ImGui::EndTable();
        }
    }

    // 7. Temperature Fitting & Estimation
    if (ImGui::CollapsingHeader("Temperature Fitting & Estimation")) {
        actions.estimateTemperature = ImGui::Button("Estimate Temperature");
        if (state.hasTemperatureEstimate) {
            if (state.estimateSucceeded) {
                ImGui::TextColored(
                    ImVec4(0.3f, 0.9f, 0.3f, 1.0f),
                    "Estimated T: %.1f +/- %.1f K",
                    state.estimatedTemperature,
                    state.temperatureUncertainty);
                ImGui::Text(
                    "Emissivity: %.3f  RMS: %.4e",
                    state.estimatedEmissivity,
                    state.fitRmsResidual);
            } else {
                ImGui::TextColored(
                    ImVec4(1.0f, 0.35f, 0.35f, 1.0f),
                    "Temperature estimate failed");
            }
        }
    }

    // 8. Export
    ImGui::Separator();
    actions.exportCSV = ImGui::Button("Export Spectrum CSV");
    ImGui::SameLine();
    actions.exportPNG = ImGui::Button("Export Plot PNG");

    ImGui::End();
    return actions;
}
