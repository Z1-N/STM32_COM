import serial
import struct
import time
import math

# --- Configuration ---
SERIAL_PORT = '/dev/ttyUSB0'   # Use 'COMx' on Windows
BAUD_RATE   = 115200

# --- IMU Data Frame Constants ---
HEADER          = b'\xAA\x55'
PACKET_ID       = 0x20
PAYLOAD_LENGTH  = 0x12  # 18 bytes

def wrap_deg_pm180(deg):
    """Maps any angle to the range (-180, 180]."""
    return ((deg + 180.0) % 360.0) - 180.0

def generate_test_data(counter):
    """
    Creates simulated IMU data and returns both the binary packet
    and a dictionary of the readable float values.
    """
    sim_time = counter * 0.1

    # --- 1. Generate Readable Float Values ---
    readable_values = {
        'rate_x':  50.0 * math.sin(sim_time),
        'rate_y':  30.0 * math.cos(sim_time),
        'rate_z':  5.0,
        'angle_x': 10.1,
        'angle_y': -8.5,
        'angle_z': wrap_deg_pm180(sim_time * 20.0),
        'accel_x': 0.050,
        'accel_y': 0.020,
        'accel_z': 0.98 + 0.5 * math.sin(sim_time * 2.0)
    }

    # --- 2. Scale floats to signed int16 for the protocol ---
    payload_ints = [
        int(readable_values['rate_x']  * 100),
        int(readable_values['rate_y']  * 100),
        int(readable_values['rate_z']  * 100),
        int(readable_values['angle_x'] * 100),
        int(readable_values['angle_y'] * 100),
        int(readable_values['angle_z'] * 100),
        int(readable_values['accel_x'] * 1000),
        int(readable_values['accel_y'] * 1000),
        int(readable_values['accel_z'] * 1000),
    ]

    # --- 3. Pack into a binary payload ---
    # '<' for little-endian, 'h' for signed 16-bit integer (9 of them)
    data_payload = struct.pack('<hhhhhhhhh', *payload_ints)

    # --- 4. Calculate Checksum ---
    checksum = (PACKET_ID + PAYLOAD_LENGTH + sum(data_payload)) & 0xFF

    # --- 5. Assemble the Full Binary Packet ---
    binary_packet = HEADER + bytes([PACKET_ID, PAYLOAD_LENGTH]) + data_payload + bytes([checksum])

    return binary_packet, readable_values

def main():
    """Main function to run the send-and-receive loop."""
    print("--- STM32 Readable Echo Test ---")
    print(f"Connecting to {SERIAL_PORT} at {BAUD_RATE} bps...")

    try:
        ser = serial.Serial(SERIAL_PORT, BAUD_RATE, timeout=1)
        print("Connection successful. Starting test...\n")

        for i in range(50):
            # Generate the binary packet
            pkt, _ = generate_test_data(i)

            # --- Print the sent packet in binary (hexadecimal) format ---
            print(f"[{i}] SENT (binary) -> {pkt.hex().upper()}")

            # Send the binary packet to the STM32
            ser.reset_input_buffer()
            ser.write(pkt)
            ser.flush()

            # Wait for the readable echo from the STM32
            echo_line = ser.readline().decode('utf-8', errors='ignore').strip()

            # --- Print the response in a clean, aligned format ---
            if echo_line:
                print(f"[{i}] ECHO <-\t\t{echo_line}\n")
            else:
                print(f"[{i}] ECHO <-\t\tFAILED: No response from STM32. (Timeout)\n")

            time.sleep(0.2)

    except serial.SerialException as e:
        print(f"\nError: Could not access serial port {SERIAL_PORT}. Details: {e}")
    except KeyboardInterrupt:
        print("\nProgram stopped by user.")
    finally:
        if 'ser' in locals() and ser.is_open:
            ser.close()
            print(f"\nSerial port {SERIAL_PORT} closed.")

if __name__ == "__main__":
    main()

