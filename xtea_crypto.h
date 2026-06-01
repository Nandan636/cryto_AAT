#ifndef XTEA_CRYPTO_H
#define XTEA_CRYPTO_H

#include <stdint.h>

// 1. The XTEA Encryption Algorithm (The Padlock)
inline void xtea_encrypt(uint32_t num_rounds, uint32_t v[2], uint32_t const key[4]) {
    uint32_t i;
    uint32_t v0 = v[0], v1 = v[1];
    uint32_t sum = 0, delta = 0x9E3779B9;
    
    for (i = 0; i < num_rounds; i++) {
        v0 += (((v1 << 4) ^ (v1 >> 5)) + v1) ^ (sum + key[sum & 3]);
        sum += delta;
        v1 += (((v0 << 4) ^ (v0 >> 5)) + v0) ^ (sum + key[(sum >> 11) & 3]);
    }
    v[0] = v0; 
    v[1] = v1;
}

// 2. The XTEA Decryption Algorithm (The Key)
// Notice that decryption is the exact inverse: it starts with the sum at its maximum 
// (delta * num_rounds) and subtracts down to zero.
inline void xtea_decrypt(uint32_t num_rounds, uint32_t v[2], uint32_t const key[4]) {
    uint32_t i;
    uint32_t v0 = v[0], v1 = v[1];
    uint32_t delta = 0x9E3779B9;
    uint32_t sum = delta * num_rounds; // Start at the end of the sum
    
    for (i = 0; i < num_rounds; i++) {
        v1 -= (((v0 << 4) ^ (v0 >> 5)) + v0) ^ (sum + key[(sum >> 11) & 3]);
        sum -= delta;
        v0 -= (((v1 << 4) ^ (v1 >> 5)) + v1) ^ (sum + key[sum & 3]);
    }
    v[0] = v0; 
    v[1] = v1;
}

#endif // XTEA_CRYPTO_H