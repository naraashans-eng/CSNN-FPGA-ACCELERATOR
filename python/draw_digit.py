import tkinter as tk
from tkinter import Button, Canvas
import serial
from PIL import Image, ImageDraw, ImageOps
import numpy as np

# ================= CONFIGURATION =================
# UPDATE THIS to match your port!
SERIAL_PORT = 'COM4'  
BAUD_RATE = 115200
# =================================================

class DigitPainter:
    def __init__(self, root):
        self.root = root
        self.root.title("FPGA Neural Net Drawer")
        
        # Connection Setup
        try:
            self.ser = serial.Serial(SERIAL_PORT, BAUD_RATE, timeout=1)
            print(f"✅ Connected to {SERIAL_PORT}")
        except Exception as e:
            print(f"❌ Error: {e}")
            self.ser = None

        # 1. The Canvas (Visual)
        # We draw on a large 280x280 canvas, then shrink it to 28x28
        self.canvas_size = 280 
        self.canvas = Canvas(root, width=self.canvas_size, height=self.canvas_size, bg='black')
        self.canvas.pack()

        # 2. The Internal Image (Data)
        # We keep a separate PIL image to handle the actual pixel data
        self.image = Image.new("L", (self.canvas_size, self.canvas_size), 0)
        self.draw = ImageDraw.Draw(self.image)

        # 3. Bind Mouse Events
        self.canvas.bind("<B1-Motion>", self.paint)

        # 4. UI Buttons
        self.btn_send = Button(root, text="SEND TO FPGA", command=self.send_to_fpga, height=2, bg="#4CAF50", fg="white")
        self.btn_send.pack(fill=tk.X, padx=5, pady=5)
        
        self.btn_clear = Button(root, text="CLEAR", command=self.clear_canvas)
        self.btn_clear.pack(fill=tk.X, padx=5, pady=5)

    def paint(self, event):
        # Brush configuration
        r = 12 # Radius (Thickness)
        x1, y1 = (event.x - r), (event.y - r)
        x2, y2 = (event.x + r), (event.y + r)
        
        # Draw on screen (Visual)
        self.canvas.create_oval(x1, y1, x2, y2, fill='white', outline='white')
        
        # Draw on internal memory (Data)
        self.draw.ellipse([x1, y1, x2, y2], fill=255, outline=255)

    def clear_canvas(self):
        self.canvas.delete("all")
        self.draw.rectangle([0, 0, self.canvas_size, self.canvas_size], fill=0)

    def send_to_fpga(self):
        if not self.ser:
            print("Serial port not connected!")
            return

        # 1. Resize the large drawing to 28x28
        img_small = self.image.resize((28, 28), Image.Resampling.LANCZOS)
        
        # 2. Flatten to raw bytes
        # Provide feedback on the console
        pixels = np.array(img_small)
        flat_bytes = pixels.flatten().tobytes()
        
        print(f"Sending drawn image... (First few bytes: {flat_bytes[:10]})")

        # 3. Send via UART
        self.ser.write(flat_bytes)
        self.ser.flush()
        
        print("✅ Data Sent! Check your LEDs.")

# --- MAIN EXECUTION ---
if __name__ == "__main__":
    root = tk.Tk()
    app = DigitPainter(root)
    root.mainloop()