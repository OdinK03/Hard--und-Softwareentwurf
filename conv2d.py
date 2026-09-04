import numpy as np

# 1. Bild definieren (5x5)
img = np.array(
    [
        [100, 100, 200, 100, 100],
        [100, 200, 200, 200, 0],
        [100, 200, 200, 100, 0],
        [0, 100, 100, 0, 0],
        [100, 100, 0, 0, 0],
    ],
    dtype=np.int32,
)

# Zero-Padding hinzufügen
padded_img = np.pad(img, pad_width=1, mode="constant", constant_values=0)

# 2. Kernel & Shift definieren 
kernel = np.array([[0, -1, 0], [-1, 4, -1], [0, -1, 0]], dtype=np.int32)
shift = 0

output = np.zeros_like(img)

# 3. Faltung berechnen
for r in range(5):
    for c in range(5):
        # 3x3 Ausschnitt holen
        window = padded_img[r : r + 3, c : c + 3]
        # MAC (Multiply-Accumulate)
        mac_sum = np.sum(window * kernel)
        # Shift (Ganzzahldivision / Rechtsshift)
        val = mac_sum >> shift
        # Sättigung [0, 255]
        val_sat = np.clip(val, 0, 255)

        output[r, c] = val_sat

        # Optional: Print-Ausgabe für bestimmte Pixel
        if (r, c) == (1, 1):
            print(
                f"Pixel (1,1) -> MAC: {mac_sum}, Nach Shift ({shift}): {val}, Sättigung: {val_sat}"
            )

print("\nErgebnisbild:")
print(output)