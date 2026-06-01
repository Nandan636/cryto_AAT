// Add these to silence OpenSSL 3.0 warnings
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"

#include <iostream>
#include <fstream>
#include <string>
#include <cstring>
#include <iomanip>  // Required for setting decimal precision
#include <sstream>  // Required for string stream manipulation
#include <stdint.h>
#include <openssl/ec.h>
#include <openssl/obj_mac.h>
#include <openssl/bn.h>
#include <openssl/sha.h>
#include <openssl/ecdsa.h>
#include <openssl/crypto.h>
//socket header
#include <sys/socket.h>
#include <arpa/inet.h>
#include <unistd.h>

#include "xtea_crypto.h" 
#include "transaction.h" // Your new Transaction blueprint

void hex_string_to_bytes(const std::string& hex, unsigned char* bytes) {
    for (size_t i = 0; i < hex.length(); i += 2) {
        std::string byteString = hex.substr(i, 2);
        bytes[i / 2] = (unsigned char)strtol(byteString.c_str(), nullptr, 16);
    }
}

int main() {
    // --- STEP 1: READ VAULT FROM PENDRIVE ---
    std::string pendrive_path = "/run/media/oldboy/BALA/cipher.txt"; 
    std::ifstream infile(pendrive_path);
    
    if (!infile.is_open()) {
        std::cerr << "Error: Cannot find vault. Is the pendrive plugged in?" << std::endl;
        return 1;
    }

    std::string pubkey_line, privkey_line;
    std::getline(infile, pubkey_line);   
    std::getline(infile, privkey_line);  
    infile.close();

    // Extract your Public Key (Sender) and the Encrypted Private Key
    std::string sender_pubkey = pubkey_line.substr(12); // Cuts off "Public Key: "
    std::string hex_cipher = privkey_line.substr(23);   // Cuts off "Encrypted Private Key: "
    
    unsigned char raw_priv_key[32];
    hex_string_to_bytes(hex_cipher, raw_priv_key);

    // --- STEP 2: BUILD THE TRANSACTION ---
    std::cout << "--- CREATE NEW TRANSACTION ---" << std::endl;
    std::string receiver_pubkey;
    double amount;

    std::cout << "Sender (You): " << sender_pubkey.substr(0, 15) << "..." << std::endl;
    std::cout << "Enter Receiver's Public Key: ";
    std::cin >> receiver_pubkey;
    std::cout << "Enter Amount to Send: ";
    std::cin >> amount;

    // Create the transaction object in memory
    Transaction tx(sender_pubkey, receiver_pubkey, amount);

    // --- STEP 3: UNLOCK THE VAULT ---
    std::string password;
    std::cout << "\nEnter Vault Password to authorize: ";
    std::cin >> password;

    unsigned char hashed_pw[SHA256_DIGEST_LENGTH];
    SHA256((const unsigned char*)password.c_str(), password.length(), hashed_pw);
    
    uint32_t xtea_key[4];
    std::memcpy(xtea_key, hashed_pw, 16);

    uint32_t* ptr = (uint32_t*)raw_priv_key;
    for (int i = 0; i < 4; i++) {
        xtea_decrypt(32, ptr + (i * 2), xtea_key);
    }

    EC_KEY *eckey = EC_KEY_new_by_curve_name(NID_secp256k1);
    BIGNUM *priv_bn = BN_bin2bn(raw_priv_key, 32, nullptr);
    EC_KEY_set_private_key(eckey, priv_bn);

    // --- STEP 4: SIGN THE TRANSACTION ---
    // 1. Manually build a standardized string instead of using tx.toString()
    std::stringstream ss;
    ss << tx.senderPubKey   // Replace with your actual struct field name if different
       << tx.receiverPubKey // Replace with your actual struct field name if different
       << std::fixed 
       << std::setprecision(2) 
       << tx.amount;
    
    std::string tx_data = ss.str(); // This is now guaranteed to be formatted exactly to 2 decimal places

    unsigned char tx_hash[SHA256_DIGEST_LENGTH];
    SHA256((const unsigned char*)tx_data.c_str(), tx_data.length(), tx_hash);

    ECDSA_SIG *signature = ECDSA_do_sign(tx_hash, SHA256_DIGEST_LENGTH, eckey);
    
    if (signature == nullptr) {
        std::cerr << "Failed to sign! Wrong password or corrupted key." << std::endl;
    } else {
        const BIGNUM *sig_r, *sig_s;
        ECDSA_SIG_get0(signature, &sig_r, &sig_s);
        
        tx.signature_r = BN_bn2hex(sig_r);
        tx.signature_s = BN_bn2hex(sig_s);
        
        // --- STEP 5: FIRE OVER TCP NETWORK ---
        std::string node_ip;
        std::cout << "\nEnter Node IP Address (e.g., 127.0.0.1 for local, 192.168.x.x for Wi-Fi): ";
        std::cin >> node_ip;

        // Build the JSON payload string in memory
        std::string json_payload = "{\n";
        json_payload += "  \"sender\": \"" + tx.senderPubKey + "\",\n";
        json_payload += "  \"receiver\": \"" + tx.receiverPubKey + "\",\n";
        json_payload += "  \"amount\": " + std::to_string(tx.amount) + ",\n";
        json_payload += "  \"signature_r\": \"" + tx.signature_r + "\",\n";
        json_payload += "  \"signature_s\": \"" + tx.signature_s + "\"\n";
        json_payload += "}\n";

        // Create a TCP Socket
        int sock = 0;
        if ((sock = socket(AF_INET, SOCK_STREAM, 0)) < 0) {
            std::cerr << "\n[NETWORK ERROR] Socket creation error" << std::endl;
            return 1;
        }

        struct sockaddr_in serv_addr;
        serv_addr.sin_family = AF_INET;
        serv_addr.sin_port = htons(8333);

        // Convert the string IP into a network format
        if (inet_pton(AF_INET, node_ip.c_str(), &serv_addr.sin_addr) <= 0) {
            std::cerr << "\n[NETWORK ERROR] Invalid address / Address not supported" << std::endl;
            return 1;
        }

        // Connect to the Node
        std::cout << "Connecting to " << node_ip << ":8333..." << std::endl;
        if (connect(sock, (struct sockaddr *)&serv_addr, sizeof(serv_addr)) < 0) {
            std::cerr << "\n[NETWORK ERROR] Connection Failed! Is the Node running?" << std::endl;
            return 1;
        }

        // Send the payload and close
        send(sock, json_payload.c_str(), json_payload.length(), 0);
        std::cout << "\nSUCCESS: Signed transaction broadcast to network!" << std::endl;
        close(sock);

        
    }

    // --- STEP 6: WIPE MEMORY ---
    OPENSSL_cleanse(raw_priv_key, 32); 
    OPENSSL_cleanse(hashed_pw, SHA256_DIGEST_LENGTH);
    OPENSSL_cleanse(xtea_key, 16);
    BN_free(priv_bn);
    EC_KEY_free(eckey);

    return 0;
}