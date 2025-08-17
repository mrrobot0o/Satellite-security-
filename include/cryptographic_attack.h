#ifndef CRYPTOGRAPHIC_ATTACK_H
#define CRYPTOGRAPHIC_ATTACK_H

#include <string>
#include <vector>
#include <map>
#include <cstdint>

class CryptographicAttackEngine {
public:
    CryptographicAttackEngine();

    std::vector<uint8_t> encryptData(const std::string& protocol, const std::vector<uint8_t>& data,
                                   const std::vector<uint8_t>& key, const std::vector<uint8_t>& iv);
    std::vector<uint8_t> decryptData(const std::string& protocol, const std::vector<uint8_t>& encrypted_data,
                                   const std::vector<uint8_t>& key, const std::vector<uint8_t>& iv);
    std::vector<uint8_t> generateKey(const std::string& protocol, int key_size);
    std::vector<uint8_t> generateIV(const std::string& protocol, int iv_size);
    std::vector<uint8_t> crackKey(const std::string& protocol, const std::vector<uint8_t>& encrypted_data,
                                 const std::vector<uint8_t>& known_plaintext, const std::vector<uint8_t>& iv);
    std::vector<uint8_t> performKnownPlaintextAttack(const std::string& protocol,
                                                   const std::vector<uint8_t>& encrypted_data,
                                                   const std::vector<uint8_t>& known_plaintext,
                                                   const std::vector<uint8_t>& iv);
    std::vector<uint8_t> performChosenPlaintextAttack(const std::string& protocol,
                                                    const std::vector<uint8_t>& chosen_plaintext,
                                                    const std::vector<uint8_t>& encrypted_chosen_plaintext,
                                                    const std::vector<uint8_t>& iv);
    std::vector<uint8_t> performCiphertextOnlyAttack(const std::string& protocol,
                                                   const std::vector<uint8_t>& encrypted_data,
                                                   const std::vector<uint8_t>& iv);
    std::vector<uint8_t> performSideChannelAttack(const std::string& protocol,
                                                const std::vector<uint8_t>& encrypted_data,
                                                const std::vector<uint8_t>& iv);
    std::vector<uint8_t> performFaultAttack(const std::string& protocol,
                                           const std::vector<uint8_t>& encrypted_data,
                                           const std::vector<uint8_t>& iv);
    std::vector<uint8_t> performDifferentialAttack(const std::string& protocol,
                                                 const std::vector<std::vector<uint8_t>>& plaintexts,
                                                 const std::vector<std::vector<uint8_t>>& ciphertexts,
                                                 const std::vector<uint8_t>& iv);
    std::vector<uint8_t> performLinearAttack(const std::string& protocol,
                                            const std::vector<std::vector<uint8_t>>& plaintexts,
                                            const std::vector<std::vector<uint8_t>>& ciphertexts,
                                            const std::vector<uint8_t>& iv);
    std::vector<uint8_t> performIntegralAttack(const std::string& protocol,
                                              const std::vector<std::vector<uint8_t>>& plaintexts,
                                              const std::vector<std::vector<uint8_t>>& ciphertexts,
                                              const std::vector<uint8_t>& iv);
    std::vector<uint8_t> performRelatedKeyAttack(const std::string& protocol,
                                                const std::vector<std::vector<uint8_t>>& plaintexts,
                                                const std::vector<std::vector<uint8_t>>& ciphertexts,
                                                const std::vector<std::vector<uint8_t>>& related_keys,
                                                const std::vector<uint8_t>& iv);

private:
    void initializeEncryptionAlgorithms();
    void initializeKnownKeys();
    void initializeKnownIVs();
    std::vector<uint8_t> aesCBCEncrypt(const std::vector<uint8_t>& data, const std::vector<uint8_t>& key,
                                      const std::vector<uint8_t>& iv);
    std::vector<uint8_t> aesCBCDecrypt(const std::vector<uint8_t>& encrypted_data, const std::vector<uint8_t>& key,
                                      const std::vector<uint8_t>& iv);
    std::vector<uint8_t> bruteForceAESKey(const std::vector<uint8_t>& encrypted_data,
                                        const std::vector<uint8_t>& known_plaintext,
                                        const std::vector<uint8_t>& iv, int key_size);
    std::vector<uint8_t> recoverAESKey(const std::vector<uint8_t>& encrypted_data,
                                     const std::vector<uint8_t>& known_plaintext,
                                     const std::vector<uint8_t>& iv, int key_size);
    std::vector<uint8_t> ciphertextOnlyAESKeyRecovery(const std::vector<uint8_t>& encrypted_data,
                                                     const std::vector<uint8_t>& iv, int key_size);
    bool isValidPlaintext(const std::vector<uint8_t>& data);
    std::vector<uint8_t> sideChannelAESKeyRecovery(const std::vector<uint8_t>& encrypted_data,
                                                 const std::vector<uint8_t>& iv, int key_size);
    std::vector<uint8_t> faultAESKeyRecovery(const std::vector<uint8_t>& encrypted_data,
                                           const std::vector<uint8_t>& iv, int key_size);
    std::vector<uint8_t> differentialAESKeyRecovery(const std::vector<std::vector<uint8_t>>& plaintexts,
                                                 const std::vector<std::vector<uint8_t>>& ciphertexts,
                                                 const std::vector<uint8_t>& iv, int key_size);
    std::vector<uint8_t> linearAESKeyRecovery(const std::vector<std::vector<uint8_t>>& plaintexts,
                                            const std::vector<std::vector<uint8_t>>& ciphertexts,
                                            const std::vector<uint8_t>& iv, int key_size);
    std::vector<uint8_t> integralAESKeyRecovery(const std::vector<std::vector<uint8_t>>& plaintexts,
                                              const std::vector<std::vector<uint8_t>>& ciphertexts,
                                              const std::vector<uint8_t>& iv, int key_size);
    std::vector<uint8_t> relatedKeyAESKeyRecovery(const std::vector<std::vector<uint8_t>>& plaintexts,
                                                const std::vector<std::vector<uint8_t>>& ciphertexts,
                                                const std::vector<std::vector<uint8_t>>& related_keys,
                                                const std::vector<uint8_t>& iv, int key_size);

    std::map<std::string, std::vector<uint8_t>> known_keys;
    std::map<std::string, std::vector<uint8_t>> known_ivs;
    std::map<std::string, std::string> encryption_algorithms;
};

#endif // CRYPTOGRAPHIC_ATTACK_H
