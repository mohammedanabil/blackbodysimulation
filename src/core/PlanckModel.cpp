#include "PlanckModel.h"

#include "Constants.h"

#include <cmath>
#include <stdexcept>

namespace {

void validatePositive(double value, const char* name)
{
    if (!std::isfinite(value) || value <= 0.0) {
        throw std::invalid_argument(name);
    }
}

/// Evaluates spectral exitance (W/m^3) for either Planck's law or Wien's approximation.
double spectralExitance(
    double wavelengthMeters,
    double temperatureKelvin,
    bool subtractOne)
{
    validatePositive(wavelengthMeters, "wavelength must be positive and finite");
    validatePositive(temperatureKelvin, "temperature must be positive and finite");

    const double exponent = (Constants::planck * Constants::speedOfLight) /
                            (wavelengthMeters * Constants::boltzmann * temperatureKelvin);

    if (exponent > 700.0 || !std::isfinite(exponent)) {
        return 0.0;
    }

    const double wavelengthToFifth = std::pow(wavelengthMeters, 5);
    const double denominator = subtractOne ? std::expm1(exponent) : std::exp(exponent);

    return 2.0 * Constants::pi * Constants::planck *
           Constants::speedOfLight * Constants::speedOfLight /
           (wavelengthToFifth * denominator);
}

} // namespace

double PlanckModel::planck(double wavelengthMeters, double temperatureKelvin)
{
    return spectralExitance(wavelengthMeters, temperatureKelvin, true);
}

double PlanckModel::rayleighJeans(double wavelengthMeters, double temperatureKelvin)
{
    validatePositive(wavelengthMeters, "wavelength must be positive and finite");
    validatePositive(temperatureKelvin, "temperature must be positive and finite");

    return 2.0 * Constants::pi * Constants::speedOfLight *
           Constants::boltzmann * temperatureKelvin /
           std::pow(wavelengthMeters, 4);
}

double PlanckModel::wienApproximation(double wavelengthMeters, double temperatureKelvin)
{
    return spectralExitance(wavelengthMeters, temperatureKelvin, false);
}

double PlanckModel::wienPeak(double temperatureKelvin)
{
    validatePositive(temperatureKelvin, "temperature must be positive and finite");
    return Constants::wien / temperatureKelvin;
}

double PlanckModel::totalPower(double temperatureKelvin)
{
    validatePositive(temperatureKelvin, "temperature must be positive and finite");
    const double temperatureSquared = temperatureKelvin * temperatureKelvin;
    return Constants::stefanBoltzmann * temperatureSquared * temperatureSquared;
}
