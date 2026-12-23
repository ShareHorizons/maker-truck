# Maker Truck

Camión radiocontrolado que imprimes en 3D, montas y programas tú mismo. Proyecto libre de **ShareHorizons** y **Robótica Maker**.

👉 Web del proyecto (piezas, manual y lista de materiales): https://sharehorizons.com/maker-truck/

## Archivos

| Archivo | Para qué sirve |
|---|---|
| `MAKER_TRUCK_V1.ino` | Programa del coche |
| `MANDO_MAKER_TRUCK_V1.ino` | Programa del mando |

## Qué necesitas

- Placa **ESP32-C3 SuperMini** (una para el coche y otra para el mando)
- Arduino IDE con el paquete **esp32** de Espressif, placa «LOLIN C3 Mini»
- Librería **RF24** (para los módulos de radio nRF24L01)
- Librería **ESP32Servo** (solo para el coche)

## Cómo cargarlo

1. Descarga los dos archivos `.ino`.
2. Ábrelos con Arduino IDE (si te lo pide, deja que cree una carpeta con el mismo nombre).
3. Cambia la dirección de radio (por ejemplo `ABC01`) para que sea la misma en el coche y en su mando, y distinta de la de otros coches.
4. Carga el programa del coche en su placa y el del mando en la otra.

Los pasos completos, con imágenes, están en el manual de montaje de la web.

## Licencia

Piezas, código y manual de Enric Palou (Robótica Maker y ShareHorizons), con licencia [CC BY-NC-SA 4.0](https://creativecommons.org/licenses/by-nc-sa/4.0/deed.es).
