import serial
import time

# Change this to your STM32 USB virtual COM port
PORT = "/dev/ttyUSB0"      

BAUDRATE = 115200     # Must match STM32 CDC settings

def main():
    try:
        ser = serial.Serial(PORT, BAUDRATE, timeout=1)
        print(f"Connected to {PORT} at {BAUDRATE} baud.")

        # Example: send data repeatedly
        while True:
            message = "Hello STM32!\n"
            ser.write(message.encode())
            print(f"Sent: {message.strip()}")
            time.sleep(1)

            # Read response if STM32 sends back
            if ser.in_waiting:
                response = ser.readline().decode().strip()
                print(f"Received: {response}")

    except serial.SerialException as e:
        print(f"Error: {e}")
    except KeyboardInterrupt:
        print("\nExiting...")
    finally:
        try:
            ser.close()
        except:
            pass

if __name__ == "__main__":
    main()
