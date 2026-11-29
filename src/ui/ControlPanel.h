#pragma once

struct AppState;

class ControlPanel {
public:
    struct Actions {
        bool exportCSV = false;
        bool exportPNG = false;
        bool estimateTemperature = false;
        bool wavelengthRangeChanged = false;
        bool pinCurrentCurve = false;
        bool clearPinnedCurves = false;
        bool fitPlot = false;
    };

    static Actions render(AppState& state);
};
