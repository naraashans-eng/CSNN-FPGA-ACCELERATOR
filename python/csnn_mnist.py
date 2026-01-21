import serial
import time
import numpy as np
import torch
from torchvision import datasets, transforms
from PIL import Image

# ================= CONFIGURATION =================
# REPLACE 'COM3' with your actual port from Device Manager!
# Windows: 'COM3', 'COM4', etc. | Linux/Mac: '/dev/ttyUSB0'
SERIAL_PORT = 'COM4' 
BAUD_RATE = 115200
# =================================================

print("--- FPGA MNIST Loader ---")
print("1. Loading MNIST Test Set (this may take a moment)...")

# Load MNIST Data
transform = transforms.Compose([transforms.ToTensor()])
try:
    mnist_test = datasets.MNIST(root='./data', train=False, download=True, transform=transform)
except Exception as e:
    print(f"Error loading MNIST: {e}")
    print("Check your internet connection or write permissions.")
    exit()

def get_image_bytes(index):
    """Extracts raw grayscale bytes from MNIST image"""
    img, label = mnist_test[index]
    # Convert float [0.0, 1.0] -> Integer [0, 255]
    img_uint8 = (img.numpy().flatten() * 255).astype(np.uint8)
    return img_uint8.tobytes(), label

def send_to_fpga(serial_conn, image_bytes):
    """Sends 784 bytes to FPGA"""
    print(f"Sending {len(image_bytes)} pixel bytes...")
    bytes_sent = serial_conn.write(image_bytes)
    serial_conn.flush()
    print(f"Done. Sent {bytes_sent} bytes.")

# --- MAIN PROGRAM ---
try:
    print(f"2. Connecting to CP2102 on {SERIAL_PORT}...")
    ser = serial.Serial(SERIAL_PORT, BAUD_RATE, timeout=1)
    print("✅ Connection Successful!")
    print("------------------------------------------------")
    
    while True:
        user_input = input("\nEnter MNIST Image Index (0-9999) or 'q' to quit: ")
        if user_input.lower() == 'q': 
            break
        
        try:
            idx = int(user_input)
            if idx < 0 or idx > 9999:
                print("Please enter a number between 0 and 9999.")
                continue

            img_data, label = get_image_bytes(idx)
            
            print(f"--- Sending Image #{idx} (Correct Label: {label}) ---")
            send_to_fpga(ser, img_data)
            
            # Helper to read binary
            binary_str = format(label, '04b')
            led_status = " | ".join(["ON" if bit == '1' else "OFF" for bit in binary_str])
            
            print(f"\n👀 CHECK YOUR BOARD LEDS NOW!")
            print(f"Expected Result (Digit {label}):")
            print(f"Binary: {binary_str}  (LD3 ... LD0)")
            print(f"Visual: [ {led_status} ]")
            
        except ValueError:
            print("Invalid input. Please enter a number.")
        except serial.SerialException as e:
            print(f"❌ Serial Error: {e}")
            break

except serial.SerialException as e:
    print(f"\n❌ COULD NOT OPEN PORT {SERIAL_PORT}")
    print("Tip: Check Device Manager to find the correct COM number.")
    print("Tip: Ensure the CP2102 is plugged in.")
except KeyboardInterrupt:
    print("\nExiting...")
finally:
    if 'ser' in locals() and ser.is_open:
        ser.close()