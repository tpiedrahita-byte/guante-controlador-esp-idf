"""
Puente Guante -> PC -> Mano
  Lee por Bluetooth (puerto COM del "Guante_Sebas") lineas  G,d1,d2,d3,d4,d5
  y cuando un dedo cambia le manda a la NUCLEO el comando  d <dedo> <pct>
  por el COM del ST-LINK (la misma consola que usas a mano).

Uso (en una terminal, con el monitor serial de VS Code CERRADO):
    python -m pip install -r requirements.txt
    python puente_guante.py COM_BLUETOOTH COM7
    ej:  python puente_guante.py COM9 COM7

Ctrl+C para salir.
"""
import sys
import time
import serial

NOMBRES = ["menique", "anular", "medio", "indice", "pulgar"]
ESPACIO_S = 0.08      # Escalona las consignas que se envian desde el computador.
TIMEOUT_S = 2.0       # Tiempo desde la ultima trama valida para avisar.


def interpretar_trama(linea):
    """Devuelve las consignas del guante para una linea valida."""
    partes = linea.removesuffix(b"\r").split(b",")
    if len(partes) != len(NOMBRES) + 1 or partes[0] != b"G":
        return None
    porcentajes = partes[1:]
    if any(pct not in (b"0", b"100") for pct in porcentajes):
        return None
    return [int(pct) for pct in porcentajes]


def main():
    if len(sys.argv) != 3:
        print(__doc__)
        sys.exit(1)
    puerto_bt, puerto_nucleo = sys.argv[1], sys.argv[2]

    print(f"Abriendo guante en {puerto_bt} y mano en {puerto_nucleo} ...")
    bt = serial.Serial(puerto_bt, 115200, timeout=0.1)
    mano = serial.Serial(puerto_nucleo, 115200, timeout=0.1)
    print("Listo. Mueve los dedos del guante.\n")

    anterior = [None] * len(NOMBRES)
    buf = b""
    t_ultima = time.monotonic()
    avisado = False

    while True:
        buf += bt.read(64)
        # descarta lo que la NUCLEO responda, para que su buffer no se llene
        mano.read(mano.in_waiting or 1)

        while b"\n" in buf:
            linea, buf = buf.split(b"\n", 1)
            dedos = interpretar_trama(linea)
            if dedos is None:
                continue
            t_ultima = time.monotonic()
            avisado = False

            for i, pct in enumerate(dedos):
                if pct != anterior[i]:
                    mano.write(f"d {i + 1} {pct}\r".encode())
                    print(f"{NOMBRES[i]:8s} -> {pct:3d} %")
                    anterior[i] = pct
                    time.sleep(ESPACIO_S)

        if time.monotonic() - t_ultima > TIMEOUT_S and not avisado:
            print("(no llegan datos del guante... revisa que este prendido)")
            avisado = True


if __name__ == "__main__":
    try:
        main()
    except KeyboardInterrupt:
        print("\nAdios")
    except serial.SerialException as e:
        print("\nError con un puerto:", e)
        print("Revisa el numero de COM y que el monitor de VS Code este cerrado.")
