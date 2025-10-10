#!/usr/bin/env python3
from flask import Flask, jsonify, request
from flask_cors import CORS
import subprocess
import os
import signal
import time
import serial
import json

app = Flask(__name__)
CORS(app)  # Allow requests from your web interface

# Serial port configuration - adjust as needed
SERIAL_PORT = '/dev/ttyACM0'  # Common for Arduino/Matrix Portal on Raspberry Pi
SERIAL_BAUD = 115200
SERIAL_TIMEOUT = 5  # Increased to 5 seconds for blocking operations (animations, delays) 

# Global serial connection
ser = None

def init_serial():
    """Initialize serial connection to Matrix Portal"""
    global ser
    try:
        if ser is None or not ser.is_open:
            ser = serial.Serial(SERIAL_PORT, SERIAL_BAUD, timeout=SERIAL_TIMEOUT)
            time.sleep(2)  # Wait for Arduino to reset
            # Clear any startup messages
            while ser.in_waiting:
                ser.readline()
            print(f"✅ Serial connection established on {SERIAL_PORT}")
            return True
    except Exception as e:
        print(f"❌ Failed to open serial port: {e}")
        return False
    return True

def send_serial_command(command, json_data=None):
    """Send command to Matrix Portal via serial and get response"""
    global ser

    if not init_serial():
        return {"error": "Serial port not available"}

    try:
        # Format command
        if json_data:
            cmd_string = f"{command}:{json.dumps(json_data)}\n"
        else:
            cmd_string = f"{command}\n"

        # Send command
        ser.write(cmd_string.encode())
        ser.flush()

        # Read response (JSON line)
        response_line = ser.readline().decode().strip()

        if response_line:
            return json.loads(response_line)
        else:
            return {"error": "No response from device"}

    except json.JSONDecodeError as e:
        return {"error": f"Invalid JSON response: {response_line}"}
    except Exception as e:
        return {"error": f"Serial communication error: {str(e)}"}

def is_camera_running():
    """Check if camera service is running"""
    try:
        result = subprocess.run(['systemctl', 'is-active', 'camera-janus'], 
                              capture_output=True, text=True)
        return result.stdout.strip() == 'active'
    except:
        return False

def get_camera_stats():
    """Get camera process statistics"""
    try:
        if not is_camera_running():
            return None
            
        result = subprocess.run(['ps', 'aux'], capture_output=True, text=True)
        lines = result.stdout.split('\n')
        
        for line in lines:
            if 'rpicam-vid' in line:
                parts = line.split()
                if len(parts) >= 11:
                    return {
                        'cpu_usage': parts[2] + '%',
                        'memory_usage': parts[3] + '%',
                        'runtime': parts[9]
                    }
        return None
    except:
        return None

@app.route('/camera/start', methods=['POST'])
def start_camera():
    try:
        if is_camera_running():
            return jsonify({"status": "already_running", "message": "Camera is already active"})
            
        subprocess.run(['sudo', 'systemctl', 'start', 'camera-janus'], check=True)
        
        # Wait a moment for service to start
        time.sleep(2)
        
        if is_camera_running():
            return jsonify({
                "status": "started", 
                "message": "Camera stream started successfully",
                "timestamp": time.time()
            })
        else:
            return jsonify({"error": "Service started but camera not detected"}), 500
            
    except subprocess.CalledProcessError as e:
        return jsonify({"error": f"Failed to start camera: {e}"}), 500

@app.route('/camera/stop', methods=['POST'])
def stop_camera():
    try:
        if not is_camera_running():
            return jsonify({"status": "already_stopped", "message": "Camera is already inactive"})
            
        subprocess.run(['sudo', 'systemctl', 'stop', 'camera-janus'], check=True)
        
        # Wait for service to stop
        time.sleep(1)
        
        return jsonify({
            "status": "stopped", 
            "message": "Camera stream stopped successfully",
            "timestamp": time.time()
        })
    except subprocess.CalledProcessError as e:
        return jsonify({"error": f"Failed to stop camera: {e}"}), 500

@app.route('/camera/status', methods=['GET'])
def camera_status():
    running = is_camera_running()
    stats = get_camera_stats() if running else None
    
    return jsonify({
        "running": running,
        "status": "active" if running else "inactive",
        "stats": stats,
        "timestamp": time.time()
    })

@app.route('/camera/restart', methods=['POST'])
def restart_camera():
    try:
        subprocess.run(['sudo', 'systemctl', 'restart', 'camera-janus'], check=True)
        
        # Wait for restart
        time.sleep(3)
        
        if is_camera_running():
            return jsonify({
                "status": "restarted", 
                "message": "Camera stream restarted successfully",
                "timestamp": time.time()
            })
        else:
            return jsonify({"error": "Restart command executed but camera not active"}), 500
            
    except subprocess.CalledProcessError as e:
        return jsonify({"error": f"Failed to restart camera: {e}"}), 500

@app.route('/health', methods=['GET'])
def health_check():
    """System health check endpoint"""
    return jsonify({
        "status": "healthy",
        "services": {
            "janus": is_service_running("janus"),
            "camera": is_camera_running(),
            "api": True
        },
        "timestamp": time.time()
    })

def is_service_running(service_name):
    try:
        result = subprocess.run(['systemctl', 'is-active', service_name],
                              capture_output=True, text=True)
        return result.stdout.strip() == 'active'
    except:
        return False

# ========== TIC-TAC-TOE GAME ROUTES (Matrix Portal) ==========

@app.route('/game/status', methods=['GET'])
def game_status():
    """Get current game status from Matrix Portal"""
    response = send_serial_command('STATUS')
    return jsonify(response)

@app.route('/game/new', methods=['POST'])
def game_new():
    """Start a new game with player configuration"""
    data = request.get_json() or {}
    response = send_serial_command('NEW', data)
    return jsonify(response)

@app.route('/game/move', methods=['POST'])
def game_move():
    """Make a move in the game"""
    data = request.get_json() or {}
    response = send_serial_command('MOVE', data)
    return jsonify(response)

@app.route('/game/reset', methods=['POST'])
def game_reset():
    """Reset the current game (keep players)"""
    response = send_serial_command('RESET')
    return jsonify(response)

@app.route('/game/fullreset', methods=['POST'])
def game_fullreset():
    """Full reset (clear everything)"""
    response = send_serial_command('FULLRESET')
    return jsonify(response)

@app.route('/game/end', methods=['POST'])
def game_end():
    """End the game and show goodbye animation"""
    response = send_serial_command('END')
    return jsonify(response)

@app.route('/game/welcome', methods=['POST'])
def game_welcome():
    """Show welcome screen"""
    response = send_serial_command('WELCOME')
    return jsonify(response)

@app.route('/game/playervs', methods=['POST'])
def game_playervs():
    """Show player vs player screen"""
    response = send_serial_command('PLAYERVS')
    return jsonify(response)

@app.route('/game/start', methods=['POST'])
def game_start():
    """Start the game and show grid"""
    response = send_serial_command('START')
    return jsonify(response)

@app.route('/game/winanim', methods=['POST'])
def game_winanim():
    """Play win animation"""
    data = request.get_json() or {}
    response = send_serial_command('WINANIM', data)
    return jsonify(response)

@app.route('/game/drawanim', methods=['POST'])
def game_drawanim():
    """Play draw animation"""
    response = send_serial_command('DRAWANIM')
    return jsonify(response)

@app.route('/game/setup', methods=['POST'])
def game_setup():
    """Setup game with clear parameter structure"""
    data = request.get_json() or {}
    response = send_serial_command('SETUP', data)
    return jsonify(response)

if __name__ == '__main__':
    print("🎥 Camera & Game Control API starting...")
    print("📡 Camera Endpoints:")
    print("   POST /camera/start   - Start camera")
    print("   POST /camera/stop    - Stop camera")
    print("   POST /camera/restart - Restart camera")
    print("   GET  /camera/status  - Get camera status")
    print("   GET  /health         - System health check")
    print("")
    print("🎮 Game Endpoints (Matrix Portal via Serial):")
    print("   GET  /game/status    - Get game status")
    print("   POST /game/new       - Start new game")
    print("   POST /game/move      - Make a move")
    print("   POST /game/reset     - Reset game")
    print("   POST /game/fullreset - Full reset")
    print("   POST /game/end       - End game")
    print("   POST /game/welcome   - Show welcome screen")
    print("   POST /game/playervs  - Show player vs screen")
    print("   POST /game/start     - Start game")
    print("   POST /game/winanim   - Play win animation")
    print("   POST /game/drawanim  - Play draw animation")
    print("   POST /game/setup     - Setup game")
    print("")
    print(f"🔌 Serial: {SERIAL_PORT} @ {SERIAL_BAUD} baud")

    # Initialize serial on startup
    init_serial()

    app.run(host='0.0.0.0', port=5000, debug=False)
