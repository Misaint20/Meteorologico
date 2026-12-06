import serial
import sys


PORT = '/dev/tty.usbserial-0001' 
BAUD = 115200
OUTPUT_FILE = 'lecturas_estacion.txt'

print(f"Conectando a {PORT} a {BAUD} bauds...")
print(f"Guardando datos en tiempo real en: {OUTPUT_FILE}")
print("Presiona Ctrl+C para detener la grabación.\n")

try:
    ser = serial.Serial(PORT, BAUD, timeout=1)
    
    with open(OUTPUT_FILE, 'a', encoding='utf-8') as f:
        while True:
            if ser.in_waiting > 0:
                # Lee la línea del ESP32 y limpia caracteres de control
                line = ser.readline().decode('utf-8', errors='ignore').strip()
                if line:
                    print(line)         
                    f.write(line + '\n') 
                    f.flush()           
                    
except serial.SerialException as e:
    print(f"\n[Error] No se pudo abrir el puerto {PORT}. Revisa que esté bien conectado o que no esté abierto en VS Code.")
    print(f"Detalle técnico: {e}")
except KeyboardInterrupt:
    print("\n\nAdquisición de datos detenida por el usuario. Archivo guardado con éxito.")
except Exception as e:
    print(f"\n[Error inesperado]: {e}")