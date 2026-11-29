# Blackbody Simulation V1.5 (Seminar Prototype)

A streamlined C++20 desktop simulation built from **V1.0** specifically for demonstrating **Solving the Ultraviolet Catastrophe** in an academic seminar presentation.

## Physics (Unified Spectral Exitance Units)

For wavelength $\lambda$ in meters and absolute temperature $T$ in kelvin, all radiation models compute **hemispherical spectral exitance** ($M_\lambda$, in $\text{W/m}^3$):

- **Planck's Quantum Law (1900):**
  $$M_\lambda(\lambda, T) = \frac{2\pi h c^2}{\lambda^5 \left(\exp\left(\frac{hc}{\lambda k_B T}\right) - 1\right)}$$
- **Rayleigh-Jeans Classical Law:**
  $$M_{\lambda,\text{RJ}}(\lambda, T) = \frac{2\pi c k_B T}{\lambda^4}$$
- **Wien's Short-Wavelength Approximation (1896):**
  $$M_{\lambda,\text{Wien}}(\lambda, T) = \frac{2\pi h c^2}{\lambda^5 \exp\left(\frac{hc}{\lambda k_B T}\right)}$$
- **Wien's Displacement Law:**
  $$\lambda_{\max} = \frac{b}{T}, \quad b = 2.897771955 \times 10^{-3}\text{ m}\cdot\text{K}$$

Physical constants match CODATA 2018 (`Constants.h`).

## Seminar Prototype Features

- **Historical Comparison Trio:** Interactive linear-scale comparison for **Planck (Quantum)**, **Rayleigh-Jeans (Classical)**, and **Wien Approximation (Short-lambda)**.
- **Semantic Ultraviolet Catastrophe Analysis Window:** Live table from Deep UV (`100 nm`) to Far IR (`20,000 nm`) with semantic error color-coding (Green $\le 10\%$, Amber $10\%\text{–}50\%$, Red $> 50\%$ / `DIVERGES!`) displaying the diagonal X-pattern failure across spectral regimes.
- **Wien Displacement ($\lambda_{\max}$) Calculation & Locus:** Live readout of $\lambda_{\max} = b / T$ for the active body and all pinned comparison temperatures, with peak scatter dots and a connecting Wien locus curve directly on the plot.
- **Visible Rainbow Spectrum & Band Markers (`380-780 nm`):** Full visible-band color gradient rendered under the curves with UV / Visible / Infrared region markers.
- **Multi-Temperature Overlay & Double-Click Fit:** Pin and compare multiple temperatures simultaneously; double-clicking the plot cleanly frames all visible curves from baseline `0` with headroom for peak labels.
- **Expanded Celestial & Thermal Presets:** `Sun`, `Sirius A`, `Rigel`, `Betelgeuse`, `Polaris`, `Incandescent Bulb`, `Human Body`, `Earth`, and `CMB (2.725 K)` with automatic millimeter-window scaling.
- **Temperature Estimation & Export:** Golden-section Planck least-squares fit, CSV data export, and PNG window export.

## Build & Test

```bash
cmake -S . -B build-seminar -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release
cmake --build build-seminar
ctest --test-dir build-seminar --output-on-failure
```
