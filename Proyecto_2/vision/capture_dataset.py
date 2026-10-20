
import argparse
import time
from pathlib import Path

import cv2

CLASES = {ord("1"): "huevo", ord("2"): "objeto", ord("3"): "vacio"}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--source", default="0")
    ap.add_argument("--sesion", required=True, help="ej. s01 (sin guion bajo)")
    ap.add_argument("--out", default="dataset")
    ap.add_argument("--cada", type=float, default=0.7, help="segundos entre fotos en auto")
    a = ap.parse_args()
    if "_" in a.sesion:
        raise SystemExit("La sesión no puede tener '_' (usa s01, luzfria, etc.)")

    src = int(a.source) if a.source.isdigit() else a.source
    cap = cv2.VideoCapture(src)
    if not cap.isOpened():
        raise SystemExit("No se pudo abrir la cámara/fuente")

    clase, auto, last = "huevo", False, 0.0
    while True:
        ok, frame = cap.read()
        if not ok:
            print("Sin fotograma, reintentando...")
            time.sleep(0.5)
            continue

        carpeta = Path(a.out) / clase
        carpeta.mkdir(parents=True, exist_ok=True)
        n = len(list(carpeta.glob(f"{clase}_{a.sesion}_*.jpg")))

        vista = frame.copy()
        cv2.putText(vista, f"{clase} | sesion {a.sesion} | fotos: {n} | auto: {auto}",
                    (10, 25), cv2.FONT_HERSHEY_SIMPLEX, 0.6, (0, 255, 0), 2)
        cv2.imshow("captura", vista)
        k = cv2.waitKey(1) & 0xFF

        guardar = False
        if k == ord("q"):
            break
        elif k in CLASES:
            clase = CLASES[k]
        elif k == ord("a"):
            auto = not auto
        elif k == ord(" "):
            guardar = True
        if auto and time.time() - last >= a.cada:
            guardar = True

        if guardar:
            ruta = carpeta / f"{clase}_{a.sesion}_{n:04d}.jpg"
            cv2.imwrite(str(ruta), frame, [cv2.IMWRITE_JPEG_QUALITY, 90])
            last = time.time()

    cap.release()
    cv2.destroyAllWindows()


if __name__ == "__main__":
    main()
