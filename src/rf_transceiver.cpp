#include "rf_transceiver.h"
#include <iostream>
#include <vector>
#include <complex>
#include <cmath>
#include <uhd/usrp/multi_usrp.hpp>
#include <uhd/types/tune_request.hpp>
#include <uhd/utils/thread_priority.hpp>
#include <uhd/utils/safe_main.hpp>
#include <uhd/stream.hpp>
#include <uhd/metadata.hpp>
#include <boost/format.hpp>
#include <boost/program_options.hpp>
#include <boost/thread.hpp>
#include <boost/chrono.hpp>
#include <boost/bind.hpp>
#include <fstream>
#include <sstream>
#include <algorithm>

RFTransceiver::RFTransceiver(const std::string& device_args) {
    // Initialize USRP device
    uhd::device_addr_t args(device_args);
    usrp = uhd::usrp::multi_usrp::make(args);

    // Set default parameters
    sample_rate = 20e6;  // 20 MS/s
    center_freq = 2.4e9; // 2.4 GHz
    tx_gain = 30.0;      // 30 dB
    rx_gain = 40.0;      // 40 dB
    bandwidth = 20e6;    // 20 MHz
    antenna = "TX/RX";   // Default antenna
    subdev = "A:0";      // Default subdevice
    clock_source = "internal"; // Default clock source

    // Configure USRP
    configureDevice();
}

void RFTransceiver::configureDevice() {
    // Set clock source
    if (!clock_source.empty()) {
        usrp->set_clock_source(clock_source);
    }

    // Set sample rate
    usrp->set_tx_rate(sample_rate);
    usrp->set_rx_rate(sample_rate);

    // Set center frequency
    uhd::tune_request_t tune_request(center_freq);
    usrp->set_tx_freq(tune_request);
    usrp->set_rx_freq(tune_request);

    // Set gain
    usrp->set_tx_gain(tx_gain);
    usrp->set_rx_gain(rx_gain);

    // Set bandwidth
    usrp->set_tx_bandwidth(bandwidth);
    usrp->set_rx_bandwidth(bandwidth);

    // Set antenna
    usrp->set_tx_antenna(antenna);
    usrp->set_rx_antenna(antenna);

    // Set subdevice
    if (!subdev.empty()) {
        usrp->set_tx_subdev_spec(subdev);
        usrp->set_rx_subdev_spec(subdev);
    }

    // Create streamers
    uhd::stream_args_t stream_args("fc32", "sc16");
    tx_stream = usrp->get_tx_stream(stream_args);
    rx_stream = usrp->get_rx_stream(stream_args);

    // Allow some setup time
    boost::this_thread::sleep(boost::posix_time::seconds(1));

    // Print configuration
    printConfiguration();
}

void RFTransceiver::printConfiguration() {
    std::cout << boost::format("Using Device: %s") % usrp->get_mboard_name() << std::endl;
    std::cout << boost::format("Actual TX Rate: %f MS/s") % (usrp->get_tx_rate()/1e6) << std::endl;
    std::cout << boost::format("Actual RX Rate: %f MS/s") % (usrp->get_rx_rate()/1e6) << std::endl;
    std::cout << boost::format("Actual TX Frequency: %f MHz") % (usrp->get_tx_freq()/1e6) << std::endl;
    std::cout << boost::format("Actual RX Frequency: %f MHz") % (usrp->get_rx_freq()/1e6) << std::endl;
    std::cout << boost::format("Actual TX Gain: %f dB") % usrp->get_tx_gain() << std::endl;
    std::cout << boost::format("Actual RX Gain: %f dB") % usrp->get_rx_gain() << std::endl;
    std::cout << boost::format("Actual TX Bandwidth: %f MHz") % (usrp->get_tx_bandwidth()/1e6) << std::endl;
    std::cout << boost::format("Actual RX Bandwidth: %f MHz") % (usrp->get_rx_bandwidth()/1e6) << std::endl;
    std::cout << boost::format("Actual TX Antenna: %s") % usrp->get_tx_antenna() << std::endl;
    std::cout << boost::format("Actual RX Antenna: %s") % usrp->get_rx_antenna() << std::endl;
    std::cout << boost::format("Clock Source: %s") % usrp->get_clock_source(0) << std::endl;
}

void RFTransceiver::setSampleRate(double rate) {
    sample_rate = rate;
    usrp->set_tx_rate(sample_rate);
    usrp->set_rx_rate(sample_rate);
}

void RFTransceiver::setCenterFrequency(double freq) {
    center_freq = freq;
    uhd::tune_request_t tune_request(center_freq);
    usrp->set_tx_freq(tune_request);
    usrp->set_rx_freq(tune_request);
}

void RFTransceiver::setTXGain(double gain) {
    tx_gain = gain;
    usrp->set_tx_gain(tx_gain);
}

void RFTransceiver::setRXGain(double gain) {
    rx_gain = gain;
    usrp->set_rx_gain(rx_gain);
}

void RFTransceiver::setBandwidth(double bw) {
    bandwidth = bw;
    usrp->set_tx_bandwidth(bandwidth);
    usrp->set_rx_bandwidth(bandwidth);
}

void RFTransceiver::setAntenna(const std::string& ant) {
    antenna = ant;
    usrp->set_tx_antenna(antenna);
    usrp->set_rx_antenna(antenna);
}

void RFTransceiver::setSubdevice(const std::string& sub) {
    subdev = sub;
    usrp->set_tx_subdev_spec(subdev);
    usrp->set_rx_subdev_spec(subdev);
}

void RFTransceiver::setClockSource(const std::string& source) {
    clock_source = source;
    usrp->set_clock_source(clock_source);
}

void RFTransceiver::transmitSignal(const std::vector<std::complex<float>>& signal, double frequency) {
    if (frequency > 0.0) {
        setCenterFrequency(frequency);
    }

    // Create a streamer
    uhd::stream_args_t stream_args("fc32", "sc16");
    uhd::tx_streamer::sptr tx_stream_local = usrp->get_tx_stream(stream_args);

    // Setup metadata
    uhd::tx_metadata_t md;
    md.start_of_burst = true;
    md.end_of_burst = false;
    md.has_time_spec = false;

    // Send the entire buffer
    size_t num_tx = tx_stream_local->send(&signal.front(), signal.size(), md);

    if (num_tx != signal.size()) {
        std::cerr << "Error during transmit: sent " << num_tx << " samples out of "
                  << signal.size() << std::endl;
    }

    // Send a mini EOB packet
    md.start_of_burst = false;
    md.end_of_burst = true;
    tx_stream_local->send("", 0, md);
}

std::vector<std::complex<float>> RFTransceiver::receiveSignal(int num_samples, double frequency) {
    if (frequency > 0.0) {
        setCenterFrequency(frequency);
    }

    // Create a streamer
    uhd::stream_args_t stream_args("fc32", "sc16");
    uhd::rx_streamer::sptr rx_stream_local = usrp->get_rx_stream(stream_args);

    // Setup streaming
    uhd::stream_cmd_t stream_cmd(uhd::stream_cmd_t::STREAM_MODE_NUM_SAMPS_AND_DONE);
    stream_cmd.num_samps = num_samples;
    stream_cmd.stream_now = true;
    rx_stream_local->issue_stream_cmd(stream_cmd);

    // Create buffer
    std::vector<std::complex<float>> buffer(num_samples);

    // Receive samples
    uhd::rx_metadata_t md;
    size_t num_rx = rx_stream_local->recv(&buffer.front(), buffer.size(), md, 3.0);

    if (md.error_code != uhd::rx_metadata_t::ERROR_CODE_NONE) {
        std::cerr << "Error during receive: " << md.strerror() << std::endl;
        return std::vector<std::complex<float>>();
    }

    // Resize buffer to actual number of samples received
    buffer.resize(num_rx);

    return buffer;
}

void RFTransceiver::continuousTransmit(const std::vector<std::complex<float>>& signal, double frequency,
                       boost::function<bool()> stop_condition) {
    if (frequency > 0.0) {
        setCenterFrequency(frequency);
    }

    // Create a streamer
    uhd::stream_args_t stream_args("fc32", "sc16");
    uhd::tx_streamer::sptr tx_stream_local = usrp->get_tx_stream(stream_args);

    // Setup metadata
    uhd::tx_metadata_t md;
    md.start_of_burst = true;
    md.end_of_burst = false;
    md.has_time_spec = false;

    // Create a thread to transmit continuously
    boost::thread transmit_thread(boost::bind(&RFTransceiver::transmitThread, this,
                                            boost::ref(signal), boost::ref(tx_stream_local),
                                            md, stop_condition));

    // Wait for the thread to finish
    transmit_thread.join();
}

void RFTransceiver::transmitThread(const std::vector<std::complex<float>>& signal,
                  uhd::tx_streamer::sptr tx_stream_local, uhd::tx_metadata_t md,
                  boost::function<bool()> stop_condition) {
    bool first_packet = true;

    while (true) {
        // Check if we should stop
        if (stop_condition && stop_condition()) {
            break;
        }

        // Send the signal
        size_t num_tx = tx_stream_local->send(&signal.front(), signal.size(), md);

        if (num_tx != signal.size()) {
            std::cerr << "Error during continuous transmit: sent " << num_tx
                      << " samples out of " << signal.size() << std::endl;
        }

        // After the first packet, we're no longer at the start of a burst
        if (first_packet) {
            md.start_of_burst = false;
            first_packet = false;
        }
    }

    // Send a mini EOB packet
    md.start_of_burst = false;
    md.end_of_burst = true;
    tx_stream_local->send("", 0, md);
}

std::vector<std::complex<float>> RFTransceiver::continuousReceive(int num_samples, double frequency,
                                                 boost::function<bool()> stop_condition) {
    if (frequency > 0.0) {
        setCenterFrequency(frequency);
    }

    // Create a streamer
    uhd::stream_args_t stream_args("fc32", "sc16");
    uhd::rx_streamer::sptr rx_stream_local = usrp->get_rx_stream(stream_args);

    // Setup streaming
    uhd::stream_cmd_t stream_cmd(uhd::stream_cmd_t::STREAM_MODE_START_CONTINUOUS);
    stream_cmd.stream_now = true;
    rx_stream_local->issue_stream_cmd(stream_cmd);

    // Create buffer
    std::vector<std::complex<float>> buffer;
    buffer.reserve(num_samples);

    // Receive samples
    uhd::rx_metadata_t md;
    std::vector<std::complex<float>> temp_buffer(1024);

    while (true) {
        // Check if we should stop
        if (stop_condition && stop_condition()) {
            break;
        }

        // Receive samples
        size_t num_rx = rx_stream_local->recv(&temp_buffer.front(), temp_buffer.size(), md, 1.0);

        if (md.error_code != uhd::rx_metadata_t::ERROR_CODE_NONE) {
            std::cerr << "Error during continuous receive: " << md.strerror() << std::endl;
            continue;
        }

        // Add samples to buffer
        buffer.insert(buffer.end(), temp_buffer.begin(), temp_buffer.begin() + num_rx);

        // Check if we've received enough samples
        if (buffer.size() >= static_cast<size_t>(num_samples)) {
            break;
        }
    }

    // Stop streaming
    stream_cmd.stream_mode = uhd::stream_cmd_t::STREAM_MODE_STOP_CONTINUOUS;
    rx_stream_local->issue_stream_cmd(stream_cmd);

    // Resize buffer to actual number of samples requested
    buffer.resize(std::min(buffer.size(), static_cast<size_t>(num_samples)));

    return buffer;
}

void RFTransceiver::jamSignal(double frequency, double bandwidth, const std::string& jam_type) {
    // Set center frequency
    setCenterFrequency(frequency);

    // Set bandwidth
    setBandwidth(bandwidth);

    // Generate jamming signal
    std::vector<std::complex<float>> jam_signal;

    if (jam_type == "noise") {
        // Generate white noise
        jam_signal = generateNoise(1024);
    } else if (jam_type == "tone") {
        // Generate tone jamming
        jam_signal = generateTone(1024, frequency);
    } else if (jam_type == "chirp") {
        // Generate chirp jamming
        jam_signal = generateChirp(1024, frequency, bandwidth);
    } else if (jam_type == "pulsed") {
        // Generate pulsed jamming
        jam_signal = generatePulsedSignal(1024, frequency, 0.5);
    } else {
        // Default to noise
        jam_signal = generateNoise(1024);
    }

    // Transmit jamming signal continuously
    continuousTransmit(jam_signal, frequency);
}

std::vector<std::complex<float>> RFTransceiver::generateNoise(int num_samples) {
    std::vector<std::complex<float>> noise(num_samples);

    // Generate white noise
    for (int i = 0; i < num_samples; i++) {
        // Generate random values between -1 and 1
        float real_ = 2.0f * (static_cast<float>(rand()) / RAND_MAX) - 1.0f;
        float imag = 2.0f * (static_cast<float>(rand()) / RAND_MAX) - 1.0f;

        // Scale to full range
        noise[i] = std::complex<float>(real_ * 32767.0f, imag * 32767.0f);
    }

    return noise;
}

std::vector<std::complex<float>> RFTransceiver::generateTone(int num_samples, double frequency) {
    std::vector<std::complex<float>> tone(num_samples);

    // Generate tone
    for (int i = 0; i < num_samples; i++) {
        double t = static_cast<double>(i) / sample_rate;
        double phase = 2.0 * M_PI * frequency * t;

        // Generate complex exponential
        tone[i] = std::complex<float>(cos(phase) * 32767.0f, sin(phase) * 32767.0f);
    }

    return tone;
}

std::vector<std::complex<float>> RFTransceiver::generateChirp(int num_samples, double start_freq, double bandwidth) {
    std::vector<std::complex<float>> chirp(num_samples);

    // Generate chirp
    double end_freq = start_freq + bandwidth;
    double chirp_duration = static_cast<double>(num_samples) / sample_rate;

    for (int i = 0; i < num_samples; i++) {
        double t = static_cast<double>(i) / sample_rate;

        // Linear chirp
        double freq = start_freq + (end_freq - start_freq) * t / chirp_duration;
        double phase = 2.0 * M_PI * start_freq * t + M_PI * (end_freq - start_freq) * t * t / chirp_duration;

        // Generate complex exponential
        chirp[i] = std::complex<float>(cos(phase) * 32767.0f, sin(phase) * 32767.0f);
    }

    return chirp;
}

std::vector<std::complex<float>> RFTransceiver::generatePulsedSignal(int num_samples, double frequency, double duty_cycle) {
    std::vector<std::complex<float>> pulsed(num_samples);

    // Generate pulsed signal
    int pulse_width = static_cast<int>(num_samples * duty_cycle);

    for (int i = 0; i < num_samples; i++) {
        if (i < pulse_width) {
            // Generate tone during pulse
            double t = static_cast<double>(i) / sample_rate;
            double phase = 2.0 * M_PI * frequency * t;

            pulsed[i] = std::complex<float>(cos(phase) * 32767.0f, sin(phase) * 32767.0f);
        } else {
            // Silence between pulses
            pulsed[i] = std::complex<float>(0.0f, 0.0f);
        }
    }

    return pulsed;
}

void RFTransceiver::spoofSignal(double original_frequency, double spoof_frequency,
                const std::vector<std::complex<float>>& original_signal) {
    // Set center frequency
    setCenterFrequency(spoof_frequency);

    // Create a spoofed signal
    std::vector<std::complex<float>> spoof_signal = original_signal;

    // Modify the signal to spoof the original
    // This is a simplified spoofing technique
    // In a real implementation, this would be more sophisticated

    // Add some noise to make it look different
    for (size_t i = 0; i < spoof_signal.size(); i++) {
        // Add small random perturbations
        float noise_real = 0.1f * (2.0f * (static_cast<float>(rand()) / RAND_MAX) - 1.0f);
        float noise_imag = 0.1f * (2.0f * (static_cast<float>(rand()) / RAND_MAX) - 1.0f);

        spoof_signal[i] += std::complex<float>(noise_real * 3276.7f, noise_imag * 3276.7f);
    }

    // Transmit spoofed signal continuously
    continuousTransmit(spoof_signal, spoof_frequency);
}

void RFTransceiver::hijackSignal(double target_frequency, const std::vector<std::complex<float>>& hijack_signal) {
    // Set center frequency
    setCenterFrequency(target_frequency);

    // Transmit hijack signal continuously
    continuousTransmit(hijack_signal, target_frequency);
}

void RFTransceiver::scanSpectrum(double start_freq, double end_freq, double step_size, const std::string& output_file) {
    std::cout << "Scanning spectrum from " << start_freq/1e6 << " MHz to "
              << end_freq/1e6 << " MHz with step size " << step_size/1e6 << " MHz" << std::endl;

    // Open output file if specified
    std::ofstream outfile;
    if (!output_file.empty()) {
        outfile.open(output_file.c_str());
        if (!outfile.is_open()) {
            std::cerr << "Error opening output file: " << output_file << std::endl;
            return;
        }

        // Write header
        outfile << "Frequency (MHz),Power (dBm)" << std::endl;
    }

    // Scan the spectrum
    for (double freq = start_freq; freq <= end_freq; freq += step_size) {
        // Set center frequency
        setCenterFrequency(freq);

        // Allow settling time
        boost::this_thread::sleep(boost::posix_time::milliseconds(100));

        // Receive samples
        std::vector<std::complex<float>> samples = receiveSignal(1024);

        // Calculate power
        float power = calculatePower(samples);

        // Print result
        std::cout << boost::format("Frequency: %.2f MHz, Power: %.2f dBm") % (freq/1e6) % power << std::endl;

        // Write to file if specified
        if (outfile.is_open()) {
            outfile << boost::format("%.2f,%.2f") % (freq/1e6) % power << std::endl;
        }
    }

    // Close output file
    if (outfile.is_open()) {
        outfile.close();
    }

    std::cout << "Spectrum scan complete." << std::endl;
}

float RFTransceiver::calculatePower(const std::vector<std::complex<float>>& samples) {
    if (samples.empty()) {
        return -200.0f; // Very low power
    }

    // Calculate average power
    float power = 0.0f;
    for (const auto& sample : samples) {
        power += std::norm(sample);
    }
    power /= samples.size();

    // Convert to dBm
    // Assuming 50 ohm impedance and full-scale range of ±1V
    float power_dbm = 10.0f * log10f(power) + 10.0f; // Approximate conversion

    return power_dbm;
}
