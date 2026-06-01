// Add these at the very top to silence OpenSSL 3.0 deprecation warnings
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"

#include <iostream>
#include <fstream>
#include <string>
#include <cstring>
#include <stdint.h>
#include <openssl/ec.h>
#include <openssl/obj_mac.h>
#include <openssl/bn.h>
#include <openssl/sha.h>
#include <openssl/crypto.h>
#include "xtea_crypto.h"



int main() {
    // --- STEP 1: GENERATE RAW KEY IN RAM ---
    EC_KEY *eckey = EC_KEY_new_by_curve_name(NID_secp256k1);
    if (eckey == nullptr || EC_KEY_generate_key(eckey) != 1) {
        std::cerr << "Error generating keys." << std::endl;
        return 1;
    }

    // Extract the Private Key into a raw 32-byte array (256 bits)
    const BIGNUM *priv_key_bn = EC_KEY_get0_private_key(eckey);
    unsigned char raw_priv_key[32];
    BN_bn2binpad(priv_key_bn, raw_priv_key, 32); // Pads with leading zeros if necessary

    // Extract the Public Key (We leave this unencrypted, as it's meant to be public)
    const EC_POINT *pub_key = EC_KEY_get0_public_key(eckey);
    const EC_GROUP *group = EC_KEY_get0_group(eckey);
    char *pub_key_hex = EC_POINT_point2hex(group, pub_key, POINT_CONVERSION_UNCOMPRESSED, nullptr);

    // --- STEP 2: GET PASSWORD & PREPARE XTEA KEY ---
    std::string password;
    std::cout << "--- SECP256K1 KEYPAIR GENERATED IN MEMORY ---" << std::endl;
    std::cout << "Enter a Vault Password to encrypt the Private Key: ";
    std::cin >> password;

    // Hash the password using SHA256 to ensure it's long enough, 
    // then take the first 16 bytes (128 bits) for XTEA
    unsigned char hashed_pw[SHA256_DIGEST_LENGTH];
    SHA256((const unsigned char*)password.c_str(), password.length(), hashed_pw);
    
    uint32_t xtea_key[4];
    std::memcpy(xtea_key, hashed_pw, 16);

    // --- STEP 3: ENCRYPT THE PRIVATE KEY IN PLACE ---
    // The private key is 32 bytes. XTEA processes 8 bytes (two uint32_t) at a time.
    // We loop exactly 4 times to encrypt the whole key.
    uint32_t* ptr = (uint32_t*)raw_priv_key; 
    for (int i = 0; i < 4; i++) {
        xtea_encrypt(32, ptr + (i * 2), xtea_key);
    }

    // --- STEP 4: WRITE TO PENDRIVE ---
    std::string pendrive_path = "/run/media/oldboy/BALA/cipher.txt"; 
    std::ofstream outfile(pendrive_path);
    
    if (outfile.is_open()) {
        // Write the public key as normal text
        outfile << "Public Key: " << pub_key_hex << "\n";
        
        // Write the encrypted private key as raw hexadecimal bytes
        outfile << "Encrypted Private Key: ";
        for(int i = 0; i < 32; i++) {
            char hex[3];
            sprintf(hex, "%02x", raw_priv_key[i]);
            outfile << hex;
        }
        outfile << "\n";
        outfile.close();
        std::cout << "\nVault Locked! Encrypted keys written to: " << pendrive_path << std::endl;
    } else {
        std::cerr << "Failed to write to pendrive! Check your path." << std::endl;
    }

    // --- STEP 5: CLEANUP AND WIPE MEMORY ---
    // OPENSSL_cleanse securely overwrites the RAM where the key was stored with zeros
    OPENSSL_cleanse(raw_priv_key, 32); 
    OPENSSL_cleanse(hashed_pw, SHA256_DIGEST_LENGTH);
    OPENSSL_cleanse(xtea_key, 16);
    
    OPENSSL_free(pub_key_hex);
    EC_KEY_free(eckey);

    return 0;
}