import serial
import time

try:
    # Open the serial port (replace 'COM1' or '/dev/ttyUSB0' with your port)
    ser = serial.Serial('/dev/ttyUSB0', 9600, timeout=1) 
    print(f"Connected to {ser.name}")

    # Write data to the serial port
    ser.write(b"Hello, device!\n") 

    # Read data from the serial port
    while True:
        if ser.in_waiting > 0:
            line = ser.readline().decode('utf-8').strip()
            print(f"Received: {line}")
        

except serial.SerialException as e:
    print(f"Error: {e}")
finally:
    if 'ser' in locals() and ser.is_open:
        ser.close()
        print("Serial port closed.")