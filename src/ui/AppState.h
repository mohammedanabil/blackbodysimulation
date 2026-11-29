#pragma once

#include <string>
#include <vector>

struct PinnedCurve {
    std::string name;
    double temperatureKelvin = 0.0;
    double peakWavelengthNm = 0.0;
    double peakExitance = 0.0;
    std::vector<double> wavelengthsNm;
    std::vector<double> exitances;
    bool visible = true;
};

struct AppState {
    double temperature = 5778.0;
    double activePeakWavelengthNm = 0.0;
    double activePeakExitance = 0.0;

    bool showRJ = false;
    bool showWien = false;
    bool showVisibleBand = true;
    bool showClassicalComparison = false;
    bool showWienPeaks = true;

    // Flexible wavelength range
    double minWavelengthNm = 100.0;
    double maxWavelengthNm = 3000.0;
    int wavelengthSamples = 1200;
    mutable bool requestPlotFit = true;

    int selectedStar = 0;
    bool estimateTemperature = false;
    bool hasTemperatureEstimate = false;
    double estimatedTemperature = 0.0;
    double temperatureUncertainty = 0.0;
    double estimatedEmissivity = 1.0;
    double fitRmsResidual = 0.0;
    bool estimateSucceeded = false;

    // Multi-curve comparison
    std::vector<PinnedCurve> pinnedCurves;

    // Temperature Animation
    bool isAnimating = false;
    double animationSpeed = 500.0; // K per second
    double animMinT = 1000.0;
    double animMaxT = 10000.0;
    int animDirection = 1;
};
