/*
  MAKER TRUCK - Mando (emisor)
  Lee los joysticks del gatillo (marcha) y del volante (dirección)
  y envía las órdenes al coche por radio (nRF24L01).

  Placa en Arduino IDE: LOLIN C3 Mini (paquete esp32 3.3.4)
  Librerías: RF24
  Manual y materiales: https://sharehorizons.com/maker-truck/

  Autores: Enric Palou, Robótica Maker y ShareHorizons
  Licencia: CC BY-NC-SA 4.0
*/

#include <SPI.h>
#include <nRF24L01.h>
#include <RF24.h>

// Pines del nRF24L01
#define PIN_CE    8
#define PIN_CSN   7
#define PIN_SCK   4
#define PIN_MISO  5
#define PIN_MOSI  6

// Joystick del volante (dirección)
#define X1_AXIS_PIN 0     // Eje horizontal: dirección
#define Y1_AXIS_PIN 1     // Eje vertical (sin uso)
#define SWITCH1_PIN 9     // Pulsador (GPIO 9 es también el botón BOOT)

// Joystick del gatillo (marcha)
#define X2_AXIS_PIN 2     // Eje horizontal (sin uso)
#define Y2_AXIS_PIN 3     // Eje vertical: marcha
#define SWITCH2_PIN 10    // Pulsador

RF24 radio(PIN_CE, PIN_CSN);

// Dirección de radio: debe ser igual en el mando y en el coche.
// Si hay varios Maker Truck juntos, cada pareja necesita la suya:
// 5 caracteres, por ejemplo 3 letras y 2 números (ABC01).
const byte ADDRESS[6] = "TRK01";

// Configuración y estado de cada eje de joystick
struct Axis {
  int pin;
  int center = 2048;
  int minVal = 0;
  int maxVal = 4095;

  float deadzone = 0.04f;   // Zona muerta (0.04 = 4 %)
  float expo = 0.50f;       // Curva: 0 = lineal, 1 = muy suave en el centro

  float filtered = 2048.0f;
  bool invert = false;
};

// Gas (marcha): respuesta más progresiva
Axis ejeGas = {Y2_AXIS_PIN};

// Dirección: algo más directa
Axis ejeDireccion = {X1_AXIS_PIN};

// Paquete de datos: debe ser exactamente igual en el coche
struct Paquete {
  int8_t direccion;       // -100 a 100
  int8_t marcha;          // -100 a 100
  uint8_t switchPressed1; // 0 o 1
  uint8_t switchPressed2; // 0 o 1
};

Paquete datos;

int gasEnviado = 0;
int direccionEnviada = 0;

// Mide el centro del joystick (media de 100 lecturas)
void calibrateAxis(Axis &axis) {
  long total = 0;

  for (int i = 0; i < 100; i++) {
    total += analogRead(axis.pin);
    delay(3);
  }

  axis.center = total / 100;
  axis.filtered = axis.center;
}

// Lee un eje y devuelve un valor entre -100 y 100
int readAxis(Axis &axis) {
  int raw = analogRead(axis.pin);

  // Filtra un poco el ruido, manteniendo una respuesta rápida
  axis.filtered = axis.filtered * 0.30f + raw * 0.70f;

  float offset = axis.filtered - axis.center;
  float recorrido;

  if (offset >= 0) {
    recorrido = axis.maxVal - axis.center;
  } else {
    recorrido = axis.center - axis.minVal;
  }

  if (recorrido <= 0) {
    return 0;
  }

  float normalized = constrain(offset / recorrido, -1.0f, 1.0f);
  float magnitud = fabsf(normalized);

  // Zona muerta alrededor del centro
  if (magnitud <= axis.deadzone) {
    return 0;
  }

  // Reescala la parte situada fuera de la zona muerta
  magnitud = (magnitud - axis.deadzone) / (1.0f - axis.deadzone);

  // Curva progresiva: menos sensibilidad cerca del centro
  float curved = (1.0f - axis.expo) * magnitud
               + axis.expo * magnitud * magnitud * magnitud;

  int output = (int)roundf(curved * 100.0f);

  if (normalized < 0) {
    output = -output;
  }

  if (axis.invert) {
    output = -output;
  }

  return output;
}

// Limita cuánto puede cambiar el valor enviado en un ciclo
int limitChange(int current, int target, int maxChange) {
  if (target > current + maxChange) {
    return current + maxChange;
  }

  if (target < current - maxChange) {
    return current - maxChange;
  }

  return target;
}

void setup() {
  Serial.begin(115200);
  delay(1000);

  Serial.println();
  Serial.println("Iniciando EMISOR nRF24L01...");

  pinMode(SWITCH1_PIN, INPUT_PULLUP);
  pinMode(SWITCH2_PIN, INPUT_PULLUP);

  analogReadResolution(12);

  analogSetPinAttenuation(X1_AXIS_PIN, ADC_11db);
  analogSetPinAttenuation(Y1_AXIS_PIN, ADC_11db);
  analogSetPinAttenuation(X2_AXIS_PIN, ADC_11db);
  analogSetPinAttenuation(Y2_AXIS_PIN, ADC_11db);

  // Ajustes de respuesta (puedes cambiarlos a tu gusto)
  ejeGas.deadzone = 0.04f;
  ejeGas.expo = 0.65f;
  ejeGas.invert = false;

  ejeDireccion.deadzone = 0.04f;
  ejeDireccion.expo = 0.45f;
  ejeDireccion.invert = true;

  Serial.println("No toques los joysticks. Calibrando centro...");
  delay(1000);

  calibrateAxis(ejeGas);
  calibrateAxis(ejeDireccion);

  Serial.print("Centro gas: ");
  Serial.println(ejeGas.center);

  Serial.print("Centro direccion: ");
  Serial.println(ejeDireccion.center);

  SPI.begin(PIN_SCK, PIN_MISO, PIN_MOSI, PIN_CSN);

  if (!radio.begin(&SPI)) {
    Serial.println("ERROR: El nRF24L01 no responde.");
    Serial.println("Revisa VCC 3.3V, GND, CE, CSN, SCK, MOSI y MISO.");

    while (true) {
      delay(1000);
    }
  }

  Serial.println("nRF24L01 detectado correctamente.");

  radio.setChannel(76);
  radio.setDataRate(RF24_1MBPS);
  radio.setPALevel(RF24_PA_LOW);
  radio.setCRCLength(RF24_CRC_16);
  radio.setAutoAck(true);
  radio.setRetries(5, 5);
  radio.setPayloadSize(sizeof(Paquete));

  radio.openWritingPipe(ADDRESS);
  radio.stopListening();

  Serial.println("EMISOR listo.");
}

void loop() {
  // Pulsadores: 1 = pulsado
  datos.switchPressed1 = digitalRead(SWITCH1_PIN) == LOW;
  datos.switchPressed2 = digitalRead(SWITCH2_PIN) == LOW;

  int gasObjetivo = readAxis(ejeGas);
  int direccionObjetivo = readAxis(ejeDireccion);

  // Suavizado, a unos 50 ciclos por segundo:
  // el gas cambia como máximo 3 puntos por ciclo
  // la dirección cambia como máximo 6 puntos por ciclo
  gasEnviado = limitChange(gasEnviado, gasObjetivo, 3);
  direccionEnviada = limitChange(direccionEnviada, direccionObjetivo, 6);

  datos.marcha = gasEnviado;
  datos.direccion = direccionEnviada;

  // Envío al coche
  bool enviado = radio.write(&datos, sizeof(datos));

  // Monitor serie: muestra los valores cada 200 ms
  static unsigned long lastPrint = 0;

  if (millis() - lastPrint >= 200) {
    lastPrint = millis();

    Serial.print("Gas objetivo: ");
    Serial.print(gasObjetivo);

    Serial.print(" | Gas enviado: ");
    Serial.print(datos.marcha);

    Serial.print(" | Direccion objetivo: ");
    Serial.print(direccionObjetivo);

    Serial.print(" | Direccion enviada: ");
    Serial.print(datos.direccion);

    Serial.print(" | SW1: ");
    Serial.print(datos.switchPressed1);

    Serial.print(" | SW2: ");
    Serial.print(datos.switchPressed2);

    Serial.print(" | Radio: ");
    Serial.println(enviado ? "OK" : "FALLO");
  }

  delay(20);
}