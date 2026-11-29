#pragma once

#include <cstdio>
#include <string>

namespace SpectralHelpers {

inline const char* classifyBand(double wavelengthNm)
{
    if (wavelengthNm < 380.0) {
        return "UV";
    }
    if (wavelengthNm <= 780.0) {
        return "Visible";
    }
    return "IR";
}

inline std::string formatWavelength(double wavelengthNm)
{
    char buf[64];
    if (wavelengthNm >= 1.0e6) {
        std::snprintf(buf, sizeof(buf), "%.3f mm", wavelengthNm * 1.0e-6);
    } else if (wavelengthNm >= 1000.0) {
        std::snprintf(buf, sizeof(buf), "%.3f um (%.0f nm)", wavelengthNm * 1.0e-3, wavelengthNm);
    } else {
        std::snprintf(buf, sizeof(buf), "%.1f nm", wavelengthNm);
    }
    return std::string(buf);
}

inline std::string formatTemperature(double temperatureKelvin)
{
    char buf[32];
    if (temperatureKelvin < 10.0) {
        std::snprintf(buf, sizeof(buf), "%.3f K", temperatureKelvin);
    } else if (temperatureKelvin < 100.0) {
        std::snprintf(buf, sizeof(buf), "%.1f K", temperatureKelvin);
    } else {
        std::snprintf(buf, sizeof(buf), "%.0f K", temperatureKelvin);
    }
    return std::string(buf);
}

} // namespace SpectralHelpers
