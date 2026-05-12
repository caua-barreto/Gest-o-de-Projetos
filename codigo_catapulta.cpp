#include <ArduinoJson.h>
#include <ESP32Servo.h>
#include "BluetoothSerial.h"

// --- MAPEAMENTO CONFORME SUA IMAGEM ---
const int STEP_PIN = 12;   // Fio verde para o A4988
const int DIR_PIN  = 14;   // Fio verde para o A4988
const int SERVO_PIN = 13;  // Fio laranja do Servo

// LEDs (Pinos identificados na sua breadboard)
const int LED_AMARELO = 21;
const int LED_VERMELHO =22;
const int LED_VERDE = 23;

// --- OBJETOS ---
BluetoothSerial SerialBT;
Servo gatilho;

// Variáveis de Controle
bool estaArmado = false;

void setup() {
  Serial.begin(115200);
  SerialBT.begin("Magic_Catapult_BT"); // Nome que aparecerá no seu celular

  pinMode(STEP_PIN, OUTPUT);
  pinMode(DIR_PIN, OUTPUT);
  pinMode(LED_AMARELO, OUTPUT);
  pinMode(LED_VERMELHO, OUTPUT);
  pinMode(LED_VERDE, OUTPUT);

  gatilho.attach(SERVO_PIN);
  gatilho.write(0); // Posição de trava

  // Estado Inicial: DESARMADO (Luz Vermelha)
  resetEstado();
  Serial.println("Sistema Iniciado - Aguardando App...");
}

void loop() {
  if (SerialBT.available()) {
    String jsonRecebido = SerialBT.readStringUntil('\n');
    processarComando(jsonRecebido);
  }
}

void processarComando(String json) {
  StaticJsonDocument<512> doc;
  DeserializationError erro = deserializeJson(doc, json);

  if (erro) return;

  // O App envia "status": true para Armar e "status": false para Lançar
  bool comandoStatus = doc["accessory"]["status"];
  
  // Pegamos a distância (se o seu app enviar esse campo no JSON)
  // Caso não envie, usamos um valor padrão de 100 passos
  int distancia = doc["distance"] | 100; 

  if (comandoStatus == true && !estaArmado) {
    armarCatapulta(distancia);
  } 
  else if (comandoStatus == false && estaArmado) {
    lancarCatapulta();
  }
}

// --- LÓGICA DE MOVIMENTO E LEDS ---

void resetEstado() {
  estaArmado = false;
  digitalWrite(LED_VERMELHO, HIGH);
  digitalWrite(LED_AMARELO, LOW);
  digitalWrite(LED_VERDE, LOW);
}

void armarCatapulta(int passos) {
  Serial.println("Preparando lançamento...");
  
  // Mudar para AMARELO (Armando)
  digitalWrite(LED_VERMELHO, LOW);
  digitalWrite(LED_AMARELO, HIGH);

  digitalWrite(DIR_PIN, HIGH); // Define direção
  
  // O motor gira conforme a "distância" recebida
  for (int i = 0; i < passos; i++) {
    digitalWrite(STEP_PIN, HIGH);
    delayMicroseconds(2000);
    digitalWrite(STEP_PIN, LOW);
    delayMicroseconds(2000);
  }

  // Mudar para VERDE (Armado e Pronto)
  estaArmado = true;
  digitalWrite(LED_AMARELO, LOW);
  digitalWrite(LED_VERDE, HIGH);
  Serial.println("PRONTA PARA LANÇAR!");
}

void lancarCatapulta() {
  Serial.println("LANÇANDO!");
  
  // O lançamento é o acionamento do Servo
  gatilho.write(90); 
  delay(1000); 
  gatilho.write(0); // Volta o gatilho para posição inicial

  // Após o lançamento, volta para o estado inicial (VERMELHO)
  Serial.println("Lançamento concluído. Resetando...");
  resetEstado();
}