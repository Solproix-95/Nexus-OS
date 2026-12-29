# Crea il suono di prova: due note morbide, prima a sinistra e poi a destra. Uso: python3 0-suono.py <file.wav>
import math, struct, sys, wave
R = 48000; n = int(R * 1.5); d = bytearray()
for i in range(n):
    t = i / R; s = []
    for inizio, nota in ((0.0, 587.33), (0.55, 880.0)):
        u = t - inizio; s.append(0 if u < 0 else min(1, u / 0.012) * math.exp(-u * 4.2) * (math.sin(2 * math.pi * nota * u) + 0.35 * math.sin(4 * math.pi * nota * u) + 0.12 * math.sin(6 * math.pi * nota * u)))
    d += struct.pack('<hh', int(9000 * (s[0] + 0.25 * s[1])), int(9000 * (s[1] + 0.25 * s[0])))
w = wave.open(sys.argv[1], 'wb'); w.setnchannels(2); w.setsampwidth(2); w.setframerate(R); w.writeframes(bytes(d)); w.close()
