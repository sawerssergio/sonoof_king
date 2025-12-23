from rembg import remove
from PIL import Image
import io

input_path = 'public/logo.png'
output_path = 'public/logo.png'

print(f"Procesando {input_path}...")

with open(input_path, 'rb') as i:
    input_data = i.read()
    output_data = remove(input_data)
    
    with open(output_path, 'wb') as o:
        o.write(output_data)

print("¡Listo! Fondo removido.")
