#ifndef SIGINT_MODULE_H
#define SIGINT_MODULE_H

#include <vector>
#include <complex>
#include <string>
#include <uhd/usrp/multi_usrp.hpp>
#include <fftw3.h>

class SIGINTModule {
public:
    struct SatelliteSignal {
        double frequency;
        double bandwidth;
        float power;
        std::string modulation_type;
        std::string protocol;
        bool encrypted;
        double doppler_shift;
        std::vector<float> fingerprint;
    };

    SIGINTModule(const std::string& device_args = "");
    ~SIGINTModule();

    void scanFrequencyRange(double start_freq, double end_freq, double step_size);
    std::vector<SatelliteSignal> getDetectedSignals() const;
    SatelliteSignal getStrongestSignal() const;
    std::vector<std::complex<float>> captureSignal(int num_samples);
    void analyzeSignal(const std::vector<std::complex<float>>& signal, double freq);

private:
    void detectPeaks(double center_freq);
    double estimateBandwidth(int peak_index);
    std::string identifyModulation(int peak_index);
    float calculateModulationConfidence(const std::vector<std::complex<float>>& original,
                                       const std::vector<std::complex<float>>& demodulated);
    std::string identifyProtocol(int peak_index);
    bool isInmarsatSignal(const std::vector<std::complex<float>>& signal);
    bool isIridiumSignal(const std::vector<std::complex<float>>& signal);
    bool isGPSignal(const std::vector<std::complex<float>>& signal);
    bool isGlonassSignal(const std::vector<std::complex<float>>& signal);
    bool isGalileoSignal(const std::vector<std::complex<float>>& signal);
    bool isDVBSSignal(const std::vector<std::complex<float>>& signal);
    bool isIntelsatSignal(const std::vector<std::complex<float>>& signal);
    bool isEncrypted(int peak_index);
    float calculateEntropy(const std::vector<std::complex<float>>& signal);
    double calculateDopplerShift(double frequency);
    std::vector<float> generateFingerprint(int peak_index);

    uhd::usrp::multi_usrp::sptr usrp;
    double sample_rate;
    double center_freq;
    double gain;
    double bandwidth;
    fftw_plan fft_plan;
    std::vector<std::complex<float>> fft_input;
    std::vector<std::complex<float>> fft_output;
    std::vector<float> power_spectrum;
    std::vector<SatelliteSignal> detected_signals;
};

#endif // SIGINT_MODULE_H
