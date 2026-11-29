#pragma once

namespace openosc::scope {
// The FFT readout's peak: resolved from DC, 6 dB over the offset's leak (README: Pk).
struct SpectrumPeak {
    static constexpr float Margin=5.6f; // 15 dB above the median bin.
    static constexpr unsigned CicOrder=4; // Spectrum's decimation filter.
    // By SpectrumWindow: first bin past the main lobe; leakage over the lobe; bin where it starts falling 1/k.
    static constexpr unsigned First[4]={2,2,2,3};
    static constexpr float Sidelobe[4]={2,.038f,.015f,.0016f},Reach[4]={1,2.5f,10,3.5f};
    // Bins 1, 2 of the packed CMSIS output without the offset's share (window: its transform at bins 0..2).
    static void lobe(const float *packed,const float (&window)[3][2],float weightSum,float (&out)[2]);
    // The bin, or 0. count, step: the transform's length and decimation; scratch: bins floats.
    static unsigned find(const float *amplitude,unsigned bins,unsigned window,unsigned count,unsigned step,
                         const float (&lobe)[2],float *scratch);
};
} // namespace openosc::scope
