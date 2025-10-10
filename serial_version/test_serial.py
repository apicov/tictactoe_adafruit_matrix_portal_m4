#!/usr/bin/env python3
"""
Test script for Matrix Portal M4 serial communication
"""
import serial
import time
import json

# Configuration
SERIAL_PORT = '/dev/ttyACM0'  # Adjust if needed
SERIAL_BAUD = 115200
SERIAL_TIMEOUT = 5  # Increased to 5 seconds for blocking operations

def send_command(ser, command, json_data=None):
    """Send command and print response"""
    # Format command
    if json_data:
        cmd_string = f"{command}:{json.dumps(json_data)}\n"
    else:
        cmd_string = f"{command}\n"

    print(f"\n📤 Sending: {cmd_string.strip()}")

    # Send command
    ser.write(cmd_string.encode())
    ser.flush()

    # Read response
    response_line = ser.readline().decode().strip()
    print(f"📥 Response: {response_line}")

    try:
        response_json = json.loads(response_line)
        print(f"✅ Parsed JSON: {json.dumps(response_json, indent=2)}")
        return response_json
    except json.JSONDecodeError as e:
        print(f"❌ JSON Parse Error: {e}")
        return None

def main():
    print("🔌 Matrix Portal M4 Serial Test")
    print(f"Port: {SERIAL_PORT} @ {SERIAL_BAUD} baud\n")

    try:
        # Open serial connection
        print("Opening serial port...")
        ser = serial.Serial(SERIAL_PORT, SERIAL_BAUD, timeout=SERIAL_TIMEOUT)
        time.sleep(2)  # Wait for Arduino reset

        # Clear any startup messages
        print("Clearing startup messages...")
        while ser.in_waiting:
            line = ser.readline().decode().strip()
            print(f"  Startup: {line}")

        print("\n" + "="*50)
        print("Starting tests...")
        print("="*50)

        # Test 1: STATUS
        print("\n[Test 1] Get game status")
        send_command(ser, "STATUS")
        time.sleep(0.5)

        # Test 2: WELCOME
        print("\n[Test 2] Show welcome screen")
        send_command(ser, "WELCOME")
        time.sleep(2)

        # Test 3: SETUP game
        print("\n[Test 3] Setup new game")
        setup_data = {
            "user_name": "Alice",
            "bot_name": "Bot",
            "user_symbol": "X",
            "starting_player": "Alice"
        }
        send_command(ser, "SETUP", setup_data)
        time.sleep(2)

        # Test 4: STATUS after setup
        print("\n[Test 4] Get status after setup")
        send_command(ser, "STATUS")
        time.sleep(0.5)

        # Test 5: START game
        print("\n[Test 5] Start game (show grid)")
        send_command(ser, "START")
        time.sleep(3)

        # Test 6: Make a move
        print("\n[Test 6] Make a move (position 5 - center)")
        move_data = {
            "position": 5,
            "player": 1
        }
        send_command(ser, "MOVE", move_data)
        time.sleep(2)

        # Test 7: Another move
        print("\n[Test 7] Make another move (position 1)")
        move_data = {
            "position": 1,
            "player": 2
        }
        send_command(ser, "MOVE", move_data)
        time.sleep(2)

        # Test 8: STATUS during game
        print("\n[Test 8] Get status during game")
        send_command(ser, "STATUS")
        time.sleep(0.5)

        # Test 9: RESET
        print("\n[Test 9] Reset game")
        send_command(ser, "RESET")
        time.sleep(2)

        # Test 10: FULLRESET
        print("\n[Test 10] Full reset")
        send_command(ser, "FULLRESET")
        time.sleep(1)

        # Test 11: Invalid command
        print("\n[Test 11] Invalid command (should return error)")
        send_command(ser, "INVALID")
        time.sleep(0.5)

        print("\n" + "="*50)
        print("✅ All tests completed!")
        print("="*50)

        # Close serial
        ser.close()

    except serial.SerialException as e:
        print(f"\n❌ Serial Error: {e}")
        print("\nTroubleshooting:")
        print("1. Check if Matrix Portal is connected")
        print("2. Verify serial port (try: ls /dev/ttyACM* or ls /dev/ttyUSB*)")
        print("3. Check permissions (may need: sudo usermod -a -G dialout $USER)")
        print("4. Make sure no other program is using the serial port")
    except KeyboardInterrupt:
        print("\n\n⚠️  Test interrupted by user")
        ser.close()
    except Exception as e:
        print(f"\n❌ Unexpected error: {e}")
        import traceback
        traceback.print_exc()

if __name__ == "__main__":
    main()
