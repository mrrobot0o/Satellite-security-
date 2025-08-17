#include "sigint_module.h"
#include <iostream>
#include <vector>
#include <complex>
#include <cmath>
#include <fftw3.h>
#include <liquid/liquid.h>
#include <uhd/usrp/multi_usrp.hpp>
#include <boost/format.hpp>
#include <boost/program_options.hpp>
#include <boost/thread.hpp>
#include <boost/chrono.hpp>
#include <fstream>
#include <sstream>
#include <algorithm>

SIGINTModule::SIGINTModule(const std::string& device_args) {
    // Initialize USRP device
    uhd::device_addr_t args(device_args);
    usrp = uhd::usrp::multi_usrp::make(args);

    // Set default parameters
    sample_rate = 20e6;  // 20 MS/s
    center_freq = 2.4e9; // 2.4 GHz
    gain = 40.0;         // 40 dB
    bandwidth = 20e6;    // 20 MHz

    // Configure USRP
    usrp->set_rx_rate(sample_rate);
    usrp->set_rx_freq(center_freq);
    usrp->set_rx_gain(gain);
    usrp->set_rx_bandwidth(bandwidth);

    // Initialize FFT
    const int fft_size = 4096;
    fft_input.resize(fft_size);
    fft_output.resize(fft_size);
    power_spectrum.resize(fft_size / 2 + 1);
    fft_plan = fftw_plan_dft_1d(fft_size,
                              reinterpret_cast<fftw_complex*>(fft_input.data()),
                              reinterpret_cast<fftw_complex*>(fft_output.data()),
                              FFTW_FORWARD, FFTW_ESTIMATE);
}

SIGINTModule::~SIGINTModule() {
    fftw_destroy_plan(fft_plan);
}

void SIGINTModule::scanFrequencyRange(double start_freq, double end_freq, double step_size) {
    std::cout << "Scanning frequency range: " << start_freq/1e6 << " MHz to "
              << end_freq/1e6 << " MHz with step size " << step_size/1e6 << " MHz" << std::endl;

    for (double freq = start_freq; freq <= end_freq; freq += step_size) {
        usrp->set_rx_freq(freq);
        boost::this_thread::sleep(boost::posix_time::milliseconds(100)); // Allow settling time

        // Capture and analyze signal
        std::vector<std::complex<float>> buffer = captureSignal(1024);
        analyzeSignal(buffer, freq);

        // Print progress
        std::cout << boost::format("Scanned %.2f MHz\r") % (freq/1e6);
        std::cout.flush();
    }

    std::cout << std::endl << "Scan complete. Detected " << detected_signals.size() << " signals." << std::endl;
}

std::vector<SIGINTModule::SatelliteSignal> SIGINTModule::getDetectedSignals() const {
    return detected_signals;
}

SIGINTModule::SatelliteSignal SIGINTModule::getStrongestSignal() const {
    if (detected_signals.empty()) {
        return SatelliteSignal();
    }

    auto strongest = std::max_element(detected_signals.begin(), detected_signals.end(),
        [](const SatelliteSignal& a, const SatelliteSignal& b) {
            return a.power < b.power;
        });

    return *strongest;
}

std::vector<std::complex<float>> SIGINTModule::captureSignal(int num_samples) {
    // Create a streamer
    uhd::stream_args_t stream_args("fc32", "sc16");
    uhd::rx_streamer::sptr rx_stream = usrp->get_rx_stream(stream_args);

    // Setup streaming
    uhd::stream_cmd_t stream_cmd(uhd::stream_cmd_t::STREAM_MODE_NUM_SAMPS_AND_DONE);
    stream_cmd.num_samps = num_samples;
    stream_cmd.stream_now = true;
    rx_stream->issue_stream_cmd(stream_cmd);

    // Create buffer
    std::vector<std::complex<float>> buffer(num_samples);

    // Receive samples
    uhd::rx_metadata_t md;
    size_t num_rx = rx_stream->recv(&buffer.front(), buffer.size(), md, 3.0);

    if (md.error_code != uhd::rx_metadata_t::ERROR_CODE_NONE) {
        std::cerr << "Error during receive: " << md.strerror() << std::endl;
        return std::vector<std::complex<float>>();
    }

    return buffer;
}

void SIGINTModule::analyzeSignal(const std::vector<std::complex<float>>& signal, double freq) {
    if (signal.empty()) {
        return;
    }

    // Copy signal to FFT input
    int fft_size = std::min(static_cast<int>(signal.size()), static_cast<int>(fft_input.size()));
    std::copy(signal.begin(), signal.begin() + fft_size, fft_input.begin());

    // Apply window function to reduce spectral leakage
    for (int i = 0; i < fft_size; i++) {
        float window = 0.5f * (1.0f - cos(2.0f * M_PI * i / (fft_size - 1)));
        fft_input[i] *= window;
    }

    // Execute FFT
    fftw_execute(fft_plan);

    // Calculate power spectrum
    for (int i = 0; i < fft_size / 2 + 1; i++) {
        power_spectrum[i] = std::norm(fft_output[i]) / (fft_size * fft_size);
    }

    // Find peaks in the spectrum
    detectPeaks(freq);
}

void SIGINTModule::detectPeaks(double center_freq) {
    const float threshold = -60.0f; // dB threshold for signal detection
    const int min_peak_width = 10;   // Minimum width of a peak in bins

    std::vector<int> peaks;
    std::vector<float> peak_powers;

    // Simple peak detection algorithm
    for (int i = 1; i < static_cast<int>(power_spectrum.size()) - 1; i++) {
        if (power_spectrum[i] > power_spectrum[i-1] &&
            power_spectrum[i] > power_spectrum[i+1] &&
            10.0f * log10(power_spectrum[i]) > threshold) {

            // Check if this is a wide enough peak
            bool wide_enough = false;
            int width = 1;

            // Check left side
            for (int j = i - 1; j >= 0 && power_spectrum[j] > power_spectrum[i] / 2.0f; j--) {
                width++;
            }

            // Check right side
            for (int j = i + 1; j < static_cast<int>(power_spectrum.size()) &&
                 power_spectrum[j] > power_spectrum[i] / 2.0f; j++) {
                width++;
            }

            if (width >= min_peak_width) {
                peaks.push_back(i);
                peak_powers.push_back(10.0f * log10(power_spectrum[i]));
            }
        }
    }

    // Create SatelliteSignal objects for detected peaks
    for (size_t i = 0; i < peaks.size(); i++) {
        SatelliteSignal sig;
        sig.frequency = center_freq + (peaks[i] - power_spectrum.size() / 2) * sample_rate / power_spectrum.size();
        sig.power = peak_powers[i];

        // Estimate bandwidth (simplified)
        sig.bandwidth = estimateBandwidth(peaks[i]);

        // Identify modulation type
        sig.modulation_type = identifyModulation(peaks[i]);

        // Identify protocol
        sig.protocol = identifyProtocol(peaks[i]);

        // Check if encrypted
        sig.encrypted = isEncrypted(peaks[i]);

        // Calculate Doppler shift
        sig.doppler_shift = calculateDopplerShift(sig.frequency);

        // Generate signal fingerprint
        sig.fingerprint = generateFingerprint(peaks[i]);

        // Add to detected signals
        detected_signals.push_back(sig);
    }
}

double SIGINTModule::estimateBandwidth(int peak_index) {
    // Find -3dB points on both sides of the peak
    float half_power = power_spectrum[peak_index] / 2.0f;

    // Left side
    int left_index = peak_index;
    while (left_index > 0 && power_spectrum[left_index] > half_power) {
        left_index--;
    }

    // Right side
    int right_index = peak_index;
    while (right_index < static_cast<int>(power_spectrum.size()) - 1 &&
           power_spectrum[right_index] > half_power) {
        right_index++;
    }

    // Calculate bandwidth in Hz
    return (right_index - left_index) * sample_rate / power_spectrum.size();
}

std::string SIGINTModule::identifyModulation(int peak_index) {
    // Extract signal around the peak
    int extract_size = 1024;
    int start_index = std::max(0, peak_index - extract_size / 2);
    int end_index = std::min(static_cast<int>(power_spectrum.size()) - 1, peak_index + extract_size / 2);

    std::vector<std::complex<float>> signal_segment(end_index - start_index);
    for (int i = start_index; i < end_index; i++) {
        signal_segment[i - start_index] = fft_output[i];
    }

    // Use liquid-dsp to identify modulation
    modtype mod_type = modtype_unknown;
    float confidence = 0.0f;

    // Try different modulations
    std::vector<modtype> mod_types = {
        LIQUID_MODEM_BPSK,
        LIQUID_MODEM_QPSK,
        LIQUID_MODEM_8PSK,
        LIQUID_MODEM_QAM16,
        LIQUID_MODEM_QAM64,
        LIQUID_MODEM_ASK,
        LIQUID_MODEM_FSK,
        LIQUID_MODEM_GMSK
    };

    std::vector<float> confidences(mod_types.size());

    for (size_t i = 0; i < mod_types.size(); i++) {
        // Create modem
        modemcf modem = modemcf_create(mod_types[i]);

        // Try to demodulate
        std::vector<std::complex<float>> demodulated(signal_segment.size());
        for (size_t j = 0; j < signal_segment.size(); j++) {
            unsigned int symbol_out;
            modemcf_demodulate(modem, signal_segment[j], &symbol_out);
            demodulated[j] = std::complex<float>(symbol_out, 0);
        }

        // Calculate confidence (simplified)
        confidences[i] = calculateModulationConfidence(signal_segment, demodulated);

        // Clean up
        modemcf_destroy(modem);
    }

    // Find the modulation with the highest confidence
    auto max_it = std::max_element(confidences.begin(), confidences.end());
    mod_type = mod_types[std::distance(confidences.begin(), max_it)];
    confidence = *max_it;

    // Convert modulation type to string
    switch (mod_type) {
        case LIQUID_MODEM_BPSK: return "BPSK";
        case LIQUID_MODEM_QPSK: return "QPSK";
        case LIQUID_MODEM_8PSK: return "8PSK";
        case LIQUID_MODEM_QAM16: return "16QAM";
        case LIQUID_MODEM_QAM64: return "64QAM";
        case LIQUID_MODEM_ASK: return "ASK";
        case LIQUID_MODEM_FSK: return "FSK";
        case LIQUID_MODEM_GMSK: return "GMSK";
        default: return "Unknown";
    }
}

float SIGINTModule::calculateModulationConfidence(const std::vector<std::complex<float>>& original,
                                   const std::vector<std::complex<float>>& demodulated) {
    // Calculate correlation between original and demodulated signals
    float correlation = 0.0f;

    for (size_t i = 0; i < original.size() && i < demodulated.size(); i++) {
        correlation += std::real(original[i] * std::conj(demodulated[i]));
    }

    // Normalize
    if (original.empty() || demodulated.empty() || std::norm(original[0]) == 0 || std::norm(demodulated[0]) == 0) return 0.0f;
    correlation /= std::sqrt(std::norm(original[0]) * std::norm(demodulated[0])) * original.size();

    return std::abs(correlation);
}

std::string SIGINTModule::identifyProtocol(int peak_index) {
    // This is a simplified protocol identification
    // In a real implementation, this would use more sophisticated techniques

    // Extract signal around the peak
    int extract_size = 4096;
    int start_index = std::max(0, peak_index - extract_size / 2);
    int end_index = std::min(static_cast<int>(power_spectrum.size()) - 1, peak_index + extract_size / 2);

    std::vector<std::complex<float>> signal_segment(end_index - start_index);
    for (int i = start_index; i < end_index; i++) {
        signal_segment[i - start_index] = fft_output[i];
    }

    // Try to identify known satellite protocols
    if (isInmarsatSignal(signal_segment)) {
        return "Inmarsat";
    } else if (isIridiumSignal(signal_segment)) {
        return "Iridium";
    } else if (isGPSignal(signal_segment)) {
        return "GPS";
    } else if (isGlonassSignal(signal_segment)) {
        return "GLONASS";
    } else if (isGalileoSignal(signal_segment)) {
        return "Galileo";
    } else if (isDVBSSignal(signal_segment)) {
        return "DVB-S";
    } else if (isIntelsatSignal(signal_segment)) {
        return "Intelsat";
    } else {
        return "Unknown";
    }
}

bool SIGINTModule::isInmarsatSignal(const std::vector<std::complex<float>>& signal) {
    // Check for Inmarsat signal characteristics
    // This is a simplified check

    // Inmarsat uses specific frequency ranges and modulation types
    // For this example, we'll just check a simple pattern

    // Calculate the average power
    float avg_power = 0.0f;
    for (const auto& sample : signal) {
        avg_power += std::norm(sample);
    }
    avg_power /= signal.size();

    // Calculate the variance
    float variance = 0.0f;
    for (const auto& sample : signal) {
        float diff = std::norm(sample) - avg_power;
        variance += diff * diff;
    }
    variance /= signal.size();

    // Inmarsat signals typically have a specific variance pattern
    // This is a very simplified check
    return variance > 0.1f && variance < 1.0f;
}

bool SIGINTModule::isIridiumSignal(const std::vector<std::complex<float>>& signal) {
    // Check for Iridium signal characteristics
    // Iridium uses TDMA with specific time slots

    // Calculate the average power
    float avg_power = 0.0f;
    for (const auto& sample : signal) {
        avg_power += std::norm(sample);
    }
    avg_power /= signal.size();

    // Iridium signals have a specific burst pattern
    // This is a very simplified check
    int burst_count = 0;
    bool in_burst = false;
    float threshold = avg_power * 2.0f;

    for (const auto& sample : signal) {
        float power = std::norm(sample);

        if (!in_burst && power > threshold) {
            in_burst = true;
            burst_count++;
        } else if (in_burst && power < threshold) {
            in_burst = false;
        }
    }

    // Iridium typically has a specific number of bursts
    return burst_count > 5 && burst_count < 20;
}

bool SIGINTModule::isGPSignal(const std::vector<std::complex<float>>& signal) {
    // Check for GPS signal characteristics
    // GPS uses CDMA with specific spreading codes

    // GPS signals are typically very weak and have specific characteristics
    // This is a very simplified check

    // Calculate the average power
    float avg_power = 0.0f;
    for (const auto& sample : signal) {
        avg_power += std::norm(sample);
    }
    avg_power /= signal.size();

    // GPS signals are typically very weak
    return avg_power < 0.01f;
}

bool SIGINTModule::isGlonassSignal(const std::vector<std::complex<float>>& signal) {
    // Check for GLONASS signal characteristics
    // GLONASS uses FDMA with specific frequency spacing

    // GLONASS signals have specific characteristics
    // This is a very simplified check

    // Calculate the average power
    float avg_power = 0.0f;
    for (const auto& sample : signal) {
        avg_power += std::norm(sample);
    }
    avg_power /= signal.size();

    // GLONASS signals are typically weak
    return avg_power < 0.01f;
}

bool SIGINTModule::isGalileoSignal(const std::vector<std::complex<float>>& signal) {
    // Check for Galileo signal characteristics
    // Galileo uses CDMA with specific spreading codes

    // Galileo signals have specific characteristics
    // This is a very simplified check

    // Calculate the average power
    float avg_power = 0.0f;
    for (const auto& sample : signal) {
        avg_power += std::norm(sample);
    }
    avg_power /= signal.size();

    // Galileo signals are typically weak
    return avg_power < 0.01f;
}

bool SIGINTModule::isDVBSSignal(const std::vector<std::complex<float>>& signal) {
    // Check for DVB-S signal characteristics
    // DVB-S uses specific modulation and framing

    // DVB-S signals have specific characteristics
    // This is a very simplified check

    // Calculate the average power
    float avg_power = 0.0f;
    for (const auto& sample : signal) {
        avg_power += std::norm(sample);
    }
    avg_power /= signal.size();

    // DVB-S signals are typically strong
    return avg_power > 0.1f;
}

bool SIGINTModule::isIntelsatSignal(const std::vector<std::complex<float>>& signal) {
    // Check for Intelsat signal characteristics
    // Intelsat uses specific modulation and framing

    // Intelsat signals have specific characteristics
    // This is a very simplified check

    // Calculate the average power
    float avg_power = 0.0f;
    for (const auto& sample : signal) {
        avg_power += std::norm(sample);
    }
    avg_power /= signal.size();

    // Intelsat signals are typically strong
    return avg_power > 0.1f;
}

bool SIGINTModule::isEncrypted(int peak_index) {
    // Check if the signal is encrypted
    // This is a simplified check

    // Extract signal around the peak
    int extract_size = 1024;
    int start_index = std::max(0, peak_index - extract_size / 2);
    int end_index = std::min(static_cast<int>(power_spectrum.size()) - 1, peak_index + extract_size / 2);

    std::vector<std::complex<float>> signal_segment(end_index - start_index);
    for (int i = start_index; i < end_index; i++) {
        signal_segment[i - start_index] = fft_output[i];
    }

    // Calculate entropy of the signal
    float entropy = calculateEntropy(signal_segment);

    // Encrypted signals typically have higher entropy
    return entropy > 0.9f;
}

float SIGINTModule::calculateEntropy(const std::vector<std::complex<float>>& signal) {
    // Calculate the entropy of the signal
    // This is a simplified calculation

    // Create histogram of signal magnitudes
    const int num_bins = 256;
    std::vector<int> histogram(num_bins, 0);

    for (const auto& sample : signal) {
        float magnitude = std::abs(sample);
        int bin = static_cast<int>(magnitude * (num_bins - 1));
        bin = std::max(0, std::min(num_bins - 1, bin));
        histogram[bin]++;
    }

    // Calculate probabilities
    std::vector<float> probabilities(num_bins);
    for (int i = 0; i < num_bins; i++) {
        probabilities[i] = static_cast<float>(histogram[i]) / signal.size();
    }

    // Calculate entropy
    float entropy = 0.0f;
    for (int i = 0; i < num_bins; i++) {
        if (probabilities[i] > 0.0f) {
            entropy -= probabilities[i] * log2f(probabilities[i]);
        }
    }

    // Normalize to [0, 1]
    return entropy / log2f(num_bins);
}

double SIGINTModule::calculateDopplerShift(double frequency) {
    // Calculate Doppler shift based on satellite motion
    // This is a simplified calculation

    // In a real implementation, this would use orbital mechanics
    // and satellite position data

    // For this example, we'll just return a random value
    return (static_cast<double>(rand()) / RAND_MAX - 0.5) * 10000.0; // ±5 kHz
}

std::vector<float> SIGINTModule::generateFingerprint(int peak_index) {
    // Generate a fingerprint for the signal
    // This is a simplified fingerprinting method

    // Extract signal around the peak
    int extract_size = 1024;
    int start_index = std::max(0, peak_index - extract_size / 2);
    int end_index = std::min(static_cast<int>(power_spectrum.size()) - 1, peak_index + extract_size / 2);

    std::vector<std::complex<float>> signal_segment(end_index - start_index);
    for (int i = start_index; i < end_index; i++) {
        signal_segment[i - start_index] = fft_output[i];
    }

    // Calculate statistical features
    std::vector<float> fingerprint;

    // Mean
    float mean = 0.0f;
    for (const auto& sample : signal_segment) {
        mean += std::abs(sample);
    }
    mean /= signal_segment.size();
    fingerprint.push_back(mean);

    // Standard deviation
    float std_dev = 0.0f;
    for (const auto& sample : signal_segment) {
        float diff = std::abs(sample) - mean;
        std_dev += diff * diff;
    }
    std_dev = sqrtf(std_dev / signal_segment.size());
    fingerprint.push_back(std_dev);

    // Skewness
    float skewness = 0.0f;
    for (const auto& sample : signal_segment) {
        float diff = std::abs(sample) - mean;
        skewness += diff * diff * diff;
    }
    skewness /= signal_segment.size();
    if (std_dev > 0)
      skewness /= (std_dev * std_dev * std_dev);
    fingerprint.push_back(skewness);

    // Kurtosis
    float kurtosis = 0.0f;
    for (const auto& sample : signal_segment) {
        float diff = std::abs(sample) - mean;
        kurtosis += diff * diff * diff * diff;
    }
    kurtosis /= signal_segment.size();
    if (std_dev > 0)
      kurtosis /= (std_dev * std_dev * std_dev * std_dev);
    kurtosis -= 3.0f; // Excess kurtosis
    fingerprint.push_back(kurtosis);

    // Spectral centroid
    float spectral_centroid = 0.0f;
    float total_power = 0.0f;
    for (size_t i = 0; i < signal_segment.size(); i++) {
        float power = std::norm(signal_segment[i]);
        spectral_centroid += i * power;
        total_power += power;
    }
    if (total_power > 0)
      spectral_centroid /= total_power;
    spectral_centroid /= signal_segment.size(); // Normalize
    fingerprint.push_back(spectral_centroid);

    // Spectral rolloff
    float spectral_rolloff = 0.0f;
    float rolloff_threshold = 0.85f * total_power;
    float cumulative_power = 0.0f;
    for (size_t i = 0; i < signal_segment.size(); i++) {
        float power = std::norm(signal_segment[i]);
        cumulative_power += power;
        if (cumulative_power >= rolloff_threshold) {
            spectral_rolloff = static_cast<float>(i) / signal_segment.size();
            break;
        }
    }
    fingerprint.push_back(spectral_rolloff);

    // Spectral flux
    float spectral_flux = 0.0f;
    for (size_t i = 1; i < signal_segment.size(); i++) {
        float diff = std::norm(signal_segment[i]) - std::norm(signal_segment[i-1]);
        if (diff > 0.0f) {
            spectral_flux += diff;
        }
    }
    spectral_flux /= signal_segment.size();
    fingerprint.push_back(spectral_flux);

    return fingerprint;
}
