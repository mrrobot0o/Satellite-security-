#ifndef RF_TRANSCEIVER_H
#define RF_TRANSCEIVER_H

#include <string>
#include <vector>
#include <complex>
#include <uhd/usrp/multi_usrp.hpp>
#include <boost/function.hpp>
#include <boost/thread.hpp>


// Forward declaration for thread
namespace uhd {
    class tx_streamer;
    class rx_streamer;
    class tx_metadata_t;
}

class RFTransceiver {
public:
    RFTransceiver(const std::string& device_args = "");
    void configureDevice();
    void printConfiguration();
    void setSampleRate(double rate);
    void setCenterFrequency(double freq);
    void setTXGain(double gain);
    void setRXGain(double gain);
    void setBandwidth(double bw);
    void setAntenna(const std::string& ant);
    void setSubdevice(const std::string& sub);
    void setClockSource(const std::string& source);
    void transmitSignal(const std::vector<std::complex<float>>& signal, double frequency = 0.0);
    std::vector<std::complex<float>> receiveSignal(int num_samples, double frequency = 0.0);
    void continuousTransmit(const std::vector<std::complex<float>>& signal, double frequency = 0.0,
                           boost::function<bool()> stop_condition = boost::function<bool()>());
    std::vector<std::complex<float>> continuousReceive(int num_samples, double frequency = 0.0,
                                                     boost::function<bool()> stop_condition = boost::function<bool()>());
    void jamSignal(double frequency, double bandwidth, const std::string& jam_type = "noise");
    void spoofSignal(double original_frequency, double spoof_frequency,
                    const std::vector<std::complex<float>>& original_signal);
    void hijackSignal(double target_frequency, const std::vector<std::complex<float>>& hijack_signal);
    void scanSpectrum(double start_freq, double end_freq, double step_size, const std::string& output_file = "");
    float calculatePower(const std::vector<std::complex<float>>& samples);

private:
    void transmitThread(const std::vector<std::complex<float>>& signal,
                      uhd::tx_streamer::sptr tx_stream, uhd::tx_metadata_t md,
                      boost::function<bool()> stop_condition);
    std::vector<std::complex<float>> generateNoise(int num_samples);
    std::vector<std::complex<float>> generateTone(int num_samples, double frequency);
    std::vector<std::complex<float>> generateChirp(int num_samples, double start_freq, double bandwidth);
    std::vector<std::complex<float>> generatePulsedSignal(int num_samples, double frequency, double duty_cycle);

    uhd::usrp::multi_usrp::sptr usrp;
    uhd::tx_streamer::sptr tx_stream;
    uhd::rx_streamer::sptr rx_stream;
    double sample_rate;
    double center_freq;
    double tx_gain;
    double rx_gain;
    double bandwidth;
    std::string antenna;
    std::string subdev;
    std::string clock_source;
};

#endif // RF_TRANSCEIVER_H
