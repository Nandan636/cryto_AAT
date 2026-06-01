import subprocess
import json
import webbrowser
import threading
from flask import Flask, request, jsonify, send_file
from flask_cors import CORS

app = Flask(__name__)
CORS(app)

SIGNER_BINARY = "./signer"

# --- NEW: Serve the HTML file directly ---
@app.route('/')
def serve_ui():
    return send_file('index.html')

@app.route('/api/send-transaction', methods=['POST'])
def send_transaction():
    try:
        data = request.json
        receiver = data.get('receiver')
        amount = str(data.get('amount'))
        password = data.get('password')
        node_ip = data.get('node_ip')

        if not all([receiver, amount, password, node_ip]):
            return jsonify({"status": "error", "message": "Missing required fields"}), 400

        print(f"[BRIDGE] Received send request for {amount} coins to {receiver}")

        process = subprocess.Popen(
            [SIGNER_BINARY],
            stdin=subprocess.PIPE,
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            text=True
        )

        inputs = f"{receiver}\n{amount}\n{password}\n{node_ip}\n"
        stdout, stderr = process.communicate(input=inputs)

        if process.returncode != 0:
            print(f"[C++ ERROR] {stderr}")
            return jsonify({"status": "error", "message": f"C++ Signer failed: {stderr}"}), 500

        if "SUCCESS" in stdout:
            return jsonify({"status": "success", "message": "Transaction signed and transmitted successfully!", "console_output": stdout})
        else:
            return jsonify({"status": "failed", "message": "Transaction failed or rejected by network.", "console_output": stdout})

    except Exception as e:
        return jsonify({"status": "error", "message": str(e)}), 500

# --- NEW: Auto-open the browser ---
def open_browser():
    webbrowser.open_new('http://127.0.0.1:5000/')

if __name__ == '__main__':
    print("[STARTING] Launching Wallet GUI...")
    # Wait 1 second for the server to start, then open the browser
    threading.Timer(1.0, open_browser).start() 
    app.run(host='0.0.0.0', port=5000, debug=False)