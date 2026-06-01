// Silence OpenSSL 3.0 warnings
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"

#include <iostream>
#include <fstream>
#include <vector>
#include <string>
#include <ctime>
#include <sstream>
#include <iomanip>
#include <openssl/sha.h>
#include <openssl/ec.h>
#include <openssl/obj_mac.h>
#include <openssl/ecdsa.h>
#include <openssl/bn.h>
//networking header for tcp
#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>

#include "transaction.h"

// SHA256 Helper
std::string sha256(const std::string str) {
    unsigned char hash[SHA256_DIGEST_LENGTH];
    SHA256_CTX sha256;
    SHA256_Init(&sha256);
    SHA256_Update(&sha256, str.c_str(), str.size());
    SHA256_Final(hash, &sha256);
    std::stringstream ss;
    for(int i = 0; i < SHA256_DIGEST_LENGTH; i++) {
        ss << std::hex << std::setw(2) << std::setfill('0') << (int)hash[i];
    }
    return ss.str();
}

// ==========================================================
// 1. THE BLOCK CLASS (Now holds a real Transaction)
// ==========================================================
class Block {
public:
    int index;
    time_t timestamp;
    Transaction tx;        // Replaced string with Transaction object
    std::string prevHash;
    std::string hash;
    int nonce;

    Block(int idx, Transaction transaction, std::string prev) : tx(transaction) {
        index = idx;
        prevHash = prev;
        timestamp = time(nullptr);
        nonce = 0;
        hash = calculateHash();
    }

    std::string calculateHash() const {
        std::stringstream ss;
        // We include the transaction hash in the block hash
        ss << index << timestamp << tx.toString() << prevHash << nonce;
        return sha256(ss.str());
    }

    void mineBlock(int difficulty) {
        std::string target(difficulty, '0');
        std::cout << "Mining block " << index << "..." << std::endl;
        while (hash.substr(0, difficulty) != target) {
            nonce++;
            hash = calculateHash();
        }
        std::cout << "Block Mined! Hash: " << hash << std::endl;
    }
};

// ==========================================================
// 2. THE BLOCKCHAIN CLASS (Now with Hard Drive Persistence)
// ==========================================================
class Blockchain {
private:
    std::vector<Block> chain;
    int difficulty;

    // --- NEW: SAVE LEDGER TO HARD DRIVE ---
    void saveLedger() {
        std::ofstream outfile("ledger.txt");
        for (const auto& block : chain) {
            outfile << block.index << "\n"
                    << block.timestamp << "\n"
                    << block.tx.senderPubKey << "\n"
                    << block.tx.receiverPubKey << "\n"
                    << block.tx.amount << "\n"
                    << block.tx.signature_r << "\n"
                    << block.tx.signature_s << "\n"
                    << block.prevHash << "\n"
                    << block.hash << "\n"
                    << block.nonce << "\n";
        }
        outfile.close();
    }

    // --- NEW: LOAD LEDGER FROM HARD DRIVE ---
    void loadLedger() {
        std::ifstream infile("ledger.txt");
        if (!infile.is_open()) {
            std::cout << "No existing ledger found. Generating Genesis Block..." << std::endl;
            Transaction genesisTx("SYSTEM", "SYSTEM", 0);
            Block genesis(0, genesisTx, "0000000000000000000000000000000000000000000000000000000000000000");
            genesis.mineBlock(difficulty);
            chain.push_back(genesis);
            saveLedger(); // Save Genesis to disk immediately
            return;
        }

        std::cout << "Loading existing ledger from disk..." << std::endl;
        std::string line;
        while (std::getline(infile, line)) {
            if (line.empty()) continue;
            
            int idx = std::stoi(line);
            
            std::string ts_str; std::getline(infile, ts_str);
            time_t ts = std::stoll(ts_str);
            
            std::string sender; std::getline(infile, sender);
            std::string receiver; std::getline(infile, receiver);
            
            std::string amt_str; std::getline(infile, amt_str);
            double amt = std::stod(amt_str);
            
            Transaction tx(sender, receiver, amt);
            std::getline(infile, tx.signature_r);
            std::getline(infile, tx.signature_s);
            
            std::string prevHash; std::getline(infile, prevHash);
            std::string hash; std::getline(infile, hash);
            
            std::string nonce_str; std::getline(infile, nonce_str);
            int nonce = std::stoi(nonce_str);

            // Rebuild the block from history
            Block b(idx, tx, prevHash);
            b.timestamp = ts;
            b.hash = hash;
            b.nonce = nonce;
            
            chain.push_back(b);
        }
        infile.close();
        std::cout << "Ledger loaded successfully! (" << chain.size() << " blocks found)\n";
    }

public:
    Blockchain() {
        difficulty = 3;
        loadLedger(); // Initialize from disk!
    }

    Block getLastBlock() const {
        return chain.back();
    }

    double getBalance(std::string address) const {
        // Give everyone a starting balance of 100 BEFORE calculating history
        double balance = 0;
        if (address != "SYSTEM") {
            balance = 100.0; 
        }

        for (const auto& block : chain) {
            if (block.tx.senderPubKey == address) {
                balance -= block.tx.amount;
            }
            if (block.tx.receiverPubKey == address) {
                balance += block.tx.amount;
            }
        }
        return balance;
    }

    bool verifySignature(const Transaction& tx) const {
        if (tx.senderPubKey == "SYSTEM") return true;

        // --- FIXED PACKING FOR CRYPTO VERIFICATION ---
        std::stringstream ss;
        ss << tx.senderPubKey 
           << tx.receiverPubKey 
           << std::fixed 
           << std::setprecision(2) 
           << tx.amount;
        std::string tx_data = ss.str(); // Guaranteed to look exactly like what the wallet signed!

        unsigned char tx_hash[SHA256_DIGEST_LENGTH];
        SHA256((const unsigned char*)tx_data.c_str(), tx_data.length(), tx_hash);

        EC_KEY *eckey = EC_KEY_new_by_curve_name(NID_secp256k1);
        EC_GROUP *group = EC_GROUP_new_by_curve_name(NID_secp256k1);
        EC_POINT *pub_point = EC_POINT_hex2point(group, tx.senderPubKey.c_str(), nullptr, nullptr);
        
        if (pub_point == nullptr || EC_KEY_set_public_key(eckey, pub_point) != 1) {
            EC_GROUP_free(group);
            EC_KEY_free(eckey);
            return false;
        }

        ECDSA_SIG *signature = ECDSA_SIG_new();
        BIGNUM *r = BN_new(); BIGNUM *s = BN_new();
        BN_hex2bn(&r, tx.signature_r.c_str()); 
        BN_hex2bn(&s, tx.signature_s.c_str());
        ECDSA_SIG_set0(signature, r, s);

        int result = ECDSA_do_verify(tx_hash, SHA256_DIGEST_LENGTH, signature, eckey);
        
        // Memory cleanup
        ECDSA_SIG_free(signature); 
        EC_POINT_free(pub_point); 
        EC_GROUP_free(group); 
        EC_KEY_free(eckey);

        return result == 1;
    }

    bool addTransaction(Transaction tx) {
        std::cout << "\n--- PROCESSING NEW TRANSACTION ---" << std::endl;
        
        if (!verifySignature(tx)) {
            std::cout << "REJECTED: Invalid ECDSA Signature! Hacker detected." << std::endl;
            return false;
        }
        
        double senderBalance = getBalance(tx.senderPubKey);
        if (senderBalance < tx.amount) {
            std::cout << "REJECTED: Insufficient funds! Balance: " << senderBalance << std::endl;
            return false;
        }

        Block newBlock(chain.size(), tx, getLastBlock().hash);
        newBlock.mineBlock(difficulty);
        chain.push_back(newBlock);
        
        // --- NEW: Save the updated chain to the hard drive immediately ---
        saveLedger(); 
        std::cout << "SUCCESS: Block added and ledger saved to disk." << std::endl;
        
        // Delete pending_tx.json so we don't accidentally process it twice
        std::remove("pending_tx.json"); 
        
        return true;
    }
};
// ==========================================================
// 3. HELPER: PARSE JSON FILE
// ==========================================================
std::string extractJsonValue(const std::string& json, const std::string& key, bool isString) {
    size_t key_pos = json.find("\"" + key + "\"");
    if (key_pos == std::string::npos) return "";
    size_t colon_pos = json.find(":", key_pos);
    
    size_t start, end;
    if (isString) {
        start = json.find("\"", colon_pos) + 1;
        end = json.find("\"", start);
    } else {
        start = json.find_first_not_of(" \t", colon_pos + 1);
        end = json.find_first_of(",\n\r}", start);
    }
    return json.substr(start, end - start);
}

// ==========================================================
// 4. MAIN EXECUTION (TCP SERVER NODE)
// ==========================================================
int main() {
    Blockchain myCoin;
    std::cout << "\n[NODE] Starting Oldboy Coin Core Node..." << std::endl;

    // 1. Create a raw TCP socket
    int server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd == 0) {
        std::cerr << "[NODE] Failed to create socket!" << std::endl;
        return 1;
    }

    // 2. Bind the socket to Port 8333 on any local Wi-Fi interface
    struct sockaddr_in address;
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = INADDR_ANY;
    address.sin_port = htons(8333);

    if (bind(server_fd, (struct sockaddr *)&address, sizeof(address)) < 0) {
        std::cerr << "[NODE] Bind failed. Is port 8333 already in use?" << std::endl;
        return 1;
    }

    // 3. Start listening for incoming connections
    if (listen(server_fd, 3) < 0) {
        std::cerr << "[NODE] Listen failed." << std::endl;
        return 1;
    }

    std::cout << "[NODE] Listening for transactions on Port 8333..." << std::endl;

    // 4. Infinite Loop: Wait for Wallet to connect, process tx, repeat.
    int addrlen = sizeof(address);
    while (true) {
        int new_socket = accept(server_fd, (struct sockaddr *)&address, (socklen_t*)&addrlen);
        if (new_socket < 0) continue;

        std::cout << "\n[NETWORK] Incoming connection detected!" << std::endl;

        // Read the JSON data sent by the Wallet
        char buffer[2048] = {0};
        read(new_socket, buffer, 2048);
        std::string json_data(buffer);
        
        close(new_socket); // Hang up the phone so we can process the data

        if (json_data.empty() || json_data.find("sender") == std::string::npos) {
            std::cout << "[NODE] Received empty or invalid data. Ignoring." << std::endl;
            continue;
        }

        std::cout << "[NETWORK] Received Transaction Data." << std::endl;

        // Parse the JSON string
        std::string sender = extractJsonValue(json_data, "sender", true);
        std::string receiver = extractJsonValue(json_data, "receiver", true);
        double amount = std::stod(extractJsonValue(json_data, "amount", false));
        
        Transaction incomingTx(sender, receiver, amount);
        incomingTx.signature_r = extractJsonValue(json_data, "signature_r", true);
        incomingTx.signature_s = extractJsonValue(json_data, "signature_s", true);

        // Submit to consensus rules
        myCoin.addTransaction(incomingTx);
        
        std::cout << "\n[NODE] Listening for next transaction on Port 8333..." << std::endl;
    }

    return 0;
}