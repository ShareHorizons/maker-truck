/*
  MAKER TRUCK - Coche (receptor)
  Recibe las órdenes del mando por radio (nRF24L01) y controla
  los dos motores (DRV8871) y el servo de la dirección.

  Placa en Arduino IDE: LOLIN C3 Mini (paquete esp32 3.3.4)
  Librerías: RF24 y ESP32Servo
  Manual y materiales: https://sharehorizons.com/maker-truck/

  Autores: Enric Palou, Robótica Maker y ShareHorizons
  Licencia: CC BY-NC-SA 4.0
*/

// Ángulos máximos del servo de dirección (90 = ruedas rectas).
// Si la dirección fuerza al llegar al tope, acerca estos valores a 90.
#define LIMITEDERECHA 130
#define LIMITEIZQUIERDA 40

#include <SPI.h>
#include <nRF24L01.h>
#include <RF24.h>
#include <ESP32Servo.h>

// Pines del nRF24L01
#define PIN_CE    8
#define PIN_CSN   7
#define PIN_SCK   4
#define PIN_MISO  5
#define PIN_MOSI  6

RF24 radio(PIN_CE, PIN_CSN);

// Dirección de radio: debe ser igual en el coche y en el mando.
// Si hay varios Maker Truck juntos, cada pareja necesita la suya:
// 5 caracteres, por ejemplo 3 letras y 2 números (ABC01).
const byte ADDRESS[6] = "TRK01";

// Servo de la dirección
Servo Sdireccion;

// Posición del servo (sin uso)
int PosSdireccion = 0;

#define tiemposervo 300 // Tiempo de espera del servo (sin uso)

int marcha = 0;           // Joystick del gatillo (- atrás, + adelante)
int direccion = 0;        // Joystick del volante (- izquierda, + derecha)
int BotonL = 0;       // Pulsador del joystick del gatillo (sin uso)
int BotonR = 0;       // Pulsador del joystick del volante (sin uso)

// Pines de los motores (DRV8871) y del servo
#define MotorIN1Pin 0      // Los 2 motores comparten estos dos pines
#define MotorIN2Pin 1
#define SdireccionPin 2

// Paquete de datos que llega del mando (igual que en el código del mando)
struct Paquete {
  int8_t direccion;       // -100 a 100
  int8_t marcha;          // -100 a 100
  uint8_t switchPressed1; // 0 o 1
  uint8_t switchPressed2; // 0 o 1
};

Paquete datos;
unsigned long ultimoPaquete = 0;  // Momento del último paquete recibido
unsigned long ultimoAviso = 0;    // Momento del último aviso de "sin señal"

// Convierte los datos recibidos (-100 a 100) en ángulo del servo
// y potencia de los motores (-255 a 255)
void MapeoJoystick(){
  direccion = datos.direccion;
  if (direccion>100){
    direccion=100;
  }
  if (direccion<-100){
    direccion=-100;
  }  
  if (direccion > 0 ){
    direccion=map(direccion, 0, 100, 90, LIMITEDERECHA);
  }
  else if(direccion< 0){
    direccion=map(direccion, 0, -100, 90, LIMITEIZQUIERDA);
  }
  else{
    direccion=90;
  }      
  marcha = datos.marcha;
  if (marcha>100){
    marcha=100;
  }
  if (marcha<-100){
    marcha=-100;
  }
  // Zona muerta: ignora valores muy pequeños
  if (marcha<5 && marcha>-5){
    marcha=0;
  }
  // Potencia mínima de 70 para que los motores arranquen
  if (marcha>5){
    marcha=map(marcha, 6, 100, 70, 255);
  }   
  if (marcha<-5){
    marcha=map(marcha, -100, -6, -255, -70);
  } 
  BotonR = datos.switchPressed1;       
  BotonL = datos.switchPressed2;       
}

// Control de los motores
void parar(){
  analogWrite(MotorIN1Pin,0);
  analogWrite(MotorIN2Pin,0);
}

void adelante(){
  analogWrite(MotorIN1Pin,marcha);
  analogWrite(MotorIN2Pin,0);
}

void atras(){
  analogWrite(MotorIN1Pin,0);
  analogWrite(MotorIN2Pin,abs(marcha));  
}

// GRAFCET de movimiento (motores)
int EstadoMovimiento = 0;
int TimerMovimiento = 0;

void IniMovimiento(){
  EstadoMovimiento = 0;
  TimerMovimiento = 0;
}

void Movimiento(){
  switch(EstadoMovimiento){

    case 0:       // Inicializamos las variables
      IniMovimiento();
      EstadoMovimiento=1;
      break;

    case 1:       // Movemos los motores según el joystick del gatillo
 
      if(marcha>0){    // Hacia adelante
        adelante();
      }
      else if (marcha<0){    // Hacia atrás
        atras();
      }
      else{             // Motores parados
        parar();
      }
      break;
  }
}

// GRAFCET de giro (servo)
int EstadoGiro = 0;
int TimerGiro = 0;

void IniGiro(){
  EstadoGiro = 0;
  TimerGiro = 0;
}

void Giro(){
  
  switch(EstadoGiro){

    case 0:             // Inicializamos las variables
      IniGiro();
      EstadoGiro=1;
      break;

    case 1:             // Movemos el servo según el joystick del volante

      Sdireccion.write(direccion);

      break;
  }
}

void setup() {
  pinMode(MotorIN1Pin, OUTPUT);
  pinMode(MotorIN2Pin, OUTPUT);

  Serial.begin(115200);
  delay(1000); 

  Serial.println();
  Serial.println("Iniciando RECEPTOR nRF24L01...");

  // Inicializamos SPI con los pines elegidos
  SPI.begin(PIN_SCK, PIN_MISO, PIN_MOSI, PIN_CSN);

  // Inicializamos el módulo de radio
  if (!radio.begin(&SPI)) {
    Serial.println("ERROR: El nRF24L01 no responde.");
    Serial.println("Revisa cables, VCC 3.3V, GND, CE, CSN, SCK, MOSI y MISO.");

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
  radio.setPayloadSize(sizeof(Paquete));

  radio.openReadingPipe(1, ADDRESS);
  radio.startListening();

  Serial.println("RECEPTOR listo. Esperando paquetes...");

  // Servo estándar de 50 Hz
  Sdireccion.setPeriodHertz(50);
  // Conectamos el servo (pulsos de 500 a 2500 microsegundos)
  Sdireccion.attach(SdireccionPin, 500, 2500);

  IniMovimiento();
  IniGiro();
}

void loop() {
  // Si ha llegado un paquete, actualizamos motores y dirección
  if (radio.available()) {
    while (radio.available()) {
      radio.read(&datos, sizeof(datos));
    }

    ultimoPaquete = millis();
    MapeoJoystick();
    Movimiento();
    Giro();
    
    Serial.print("direccion: ");
    Serial.println(direccion);
    Serial.print("marcha: ");
    Serial.println(marcha);

  }

  // Seguridad: tras 2 segundos sin señal, el coche se detiene
  if (millis() - ultimoPaquete > 2000) {
    if (millis() - ultimoAviso > 2000) {
      ultimoAviso = millis();
      Serial.println("Sin paquetes recibidos...");
      parar();    // Parar motores
      Sdireccion.write(90); // Servo recto
    }
  }

}
