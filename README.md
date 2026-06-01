



# Hardware-Backed Cryptocurrency Wallet & Custom Node

A from-scratch implementation of a decentralized blockchain node and a hardware-secured cryptocurrency wallet. Built entirely in C++ and Python, this project demonstrates the low-level lifecycle of a secure transaction over a raw TCP network. 

It features custom-implemented cryptography, hardware-level key storage, and a built-in architecture for demonstrating a Man-in-the-Middle (MITM) attack to visually prove the necessity of asymmetric cryptographic signatures.

## 🚀 Features

* **Hardware Vault (USB):** Private keys are encrypted using a hardcoded **XTEA** symmetric block cipher and stored on a physical USB drive.
* **Asymmetric Signatures:** Transactions are hashed via **SHA-256** and signed using **ECDSA (secp256k1)** via OpenSSL before leaving the machine.
* **Custom TCP Protocol:** Nodes communicate using raw POSIX `<sys/socket.h>` sockets, stripping away high-level abstractions to show exactly how bytes move across a network.
* **Cross-Platform Bridge:** A Python Flask backend safely wraps the C++ executable binaries and serves a modern Tailwind CSS web interface.
* **Cryptanalysis Demo Engine:** Includes a pre-built proxy script to actively intercept, alter, and forward packets mid-air to demonstrate MITM attacks and signature validation failures.

## 🏗️ Architecture Stack

* **Core Node & Signing Engine:** C++17, OpenSSL
* **Local API Bridge:** Python 3, Flask
* **Frontend UI:** Vanilla JavaScript, HTML5, Tailwind CSS
* **Network Infrastructure:** Linux POSIX Sockets, TCP/IP

## 📋 Prerequisites

To compile and run this project, you need a Linux environment (e.g., Fedora, Ubuntu, or WSL) with the following installed:

```bash
# Install g++ compiler and OpenSSL development libraries
sudo dnf install gcc-c++ openssl-devel   # For Fedora
sudo apt install g++ libssl-dev          # For Ubuntu/Debian

# Install Python requirements
pip install flask flask-cors

```

## 🛠️ Setup & Compilation

1. **Clone the repository:**
```bash
git clone [https://github.com/YourUsername/hardware-crypto-wallet.git](https://github.com/YourUsername/hardware-crypto-wallet.git)
cd hardware-crypto-wallet

```


2. **Compile the C++ Engines:**
```bash
g++ signer.cpp -o signer -lssl -lcrypto
g++ blockchain.cpp -o blockchain -lssl -lcrypto

```


3. **Make the launch script executable:**
```bash
chmod +x start_demo.sh

```



## 💻 Usage & Demo Execution

This project is designed to be demonstrated across multiple computers, though it can be simulated locally using `127.0.0.1`.

### Standard Transaction Flow (The "Happy Path")

1. Run the Node on **Computer 2**:
```bash
./blockchain

```


2. Run the Wallet UI on **Computer 1** (with your USB vault plugged in):
```bash
./start_demo.sh

```


3. Open the browser (it should open automatically) to `http://localhost:5000`. Enter the receiver's public key, the amount, the Node's IP address, and your USB Vault password to sign and broadcast.

### 🕵️ Man-in-the-Middle (MITM) Attack Demo

To demonstrate network interception and the power of ECDSA signatures:

1. **Start the Node (Computer 2):** `./blockchain` (Listening on port 8333)
2. **Start the Hacker Proxy (Computer 3):** Open `hacker.py`, change the `FORWARD_TO_IP` to Computer 2's IP address, and run:
```bash
python hacker.py

```


*(This listens on port 9999 and actively alters the JSON payload "amount" field in transit).*
3. **Launch the Attack (Computer 1):** Open the Wallet UI. For the "Node IP Address" field, enter the IP of **Computer 3** (the hacker) instead of the actual node. Hit send.

**The Result:** The hacker machine successfully alters the transaction amount over the wire, but the receiving Node calculates a signature mismatch based on the altered data and firmly rejects the transaction with: `REJECTED: Invalid ECDSA Signature! Hacker detected.`

## 🔒 Security Disclaimer

This codebase is an **educational proof-of-concept**. Do not use this implementation to store real cryptographic assets, Bitcoin, or Ethereum. The memory management, key handling, and custom cipher implementations are designed for conceptual clarity and demonstration purposes, not production-grade financial security.


