import sys

import serial
from serial.tools import list_ports

BAUD = 115200
OUTPUT_FILE = 'lecturas_estacion.txt'


def puertos_disponibles():
    return [p.device for p in list_ports.comports()]


def pedir_puerto():
    # También vale pasarlo como argumento: python logger.py COM5
    if len(sys.argv) > 1:
        return sys.argv[1]

    disponibles = puertos_disponibles()
    if disponibles:
        print("Puertos detectados:")
        for nombre in disponibles:
            print(f"  - {nombre}")
    else:
        print("No se detectó ningún puerto serie. Conecta el ESP32 por USB.")

    while True:
        sugerencia = f" [{disponibles[0]}]" if len(disponibles) == 1 else ""
        texto = input(f"Puerto serie{sugerencia}: ").strip()
        if texto:
            return texto
        if len(disponibles) == 1:
            return disponibles[0]
        print("Escribe el puerto, por ejemplo COM3 o /dev/ttyUSB0.")


def abrir_puerto(puerto):
    while True:
        try:
            return serial.Serial(puerto, BAUD, timeout=1)
        except serial.SerialException as e:
            disponibles = puertos_disponibles()
            print(f"\n[Error] No se pudo abrir {puerto}: {e}")
            print(f"Disponibles ahora: {', '.join(disponibles) if disponibles else 'ninguno'}")
            puerto = input("Prueba con otro puerto (Enter para salir): ").strip()
            if not puerto:
                sys.exit(1)


def main():
    puerto = pedir_puerto()

    print(f"Conectando a {puerto} a {BAUD} bauds...")
    print(f"Guardando datos en tiempo real en: {OUTPUT_FILE}")
    print("Presiona Ctrl+C para detener la grabación.\n")

    ser = abrir_puerto(puerto)

    try:
        with open(OUTPUT_FILE, 'a', encoding='utf-8') as f:
            while True:
                if ser.in_waiting > 0:
                    # Lee la línea del ESP32 y limpia caracteres de control
                    line = ser.readline().decode('utf-8', errors='ignore').strip()
                    if line:
                        print(line)
                        f.write(line + '\n')
                        f.flush()
    except KeyboardInterrupt:
        print("\n\nAdquisición de datos detenida por el usuario. Archivo guardado con éxito.")
    except Exception as e:
        print(f"\n[Error inesperado]: {e}")


if __name__ == "__main__":
    main()
