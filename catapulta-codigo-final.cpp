#include <WiFi.h>
#include <WebServer.h>
#include <ESP32Servo.h>

// --- MAPEAMENTO DE PINOS ---
#define PIN_SERVO 18

// Pinos dos Motores de Passo
#define PIN_IN1 13
#define PIN_IN2 12
#define PIN_IN3 14
#define PIN_IN4 27

#define PIN_IN1_M2 25
#define PIN_IN2_M2 26
#define PIN_IN3_M2 32
#define PIN_IN4_M2 33

// Pinos dos LEDs Indicadores
#define PIN_LED_VERMELHO 19 // Indica que NÃO está armado
#define PIN_LED_AMARELO  21 // Indica que está ARMANDO (tensionando) ou ARMADO
#define PIN_LED_VERDE    22 // Indica que está LANÇANDO

// --- CONFIGURAÇÃO DO SERVO (Ângulos de disparo) ---
Servo servoGatilho;
const int ANGULO_FECHADO = 0;    // Posição inicial/trava
const int ANGULO_ABERTO = 90;    // Posição de disparo/liberação

// --- VARIÁVEIS DE CONTROLE DOS MOTORES DE PASSO ---
int posicaoAtual = 0;
int posicaoAlvo = 0;
const int TEMPO_PASSO = 5; // Milissegundos entre cada passo (aumente para 5 ou 10 se o motor ficar fraco)

// Matriz de passo completo (4 passos) para o ULN2003
const int sequenciaPassos[4][4] = {
  {1, 1, 0, 0},
  {0, 1, 1, 0},
  {0, 0, 1, 1},
  {1, 0, 0, 1}
};
int indicePasso = 0;

// --- CONFIGURAÇÃO DO SERVIDOR WEB ---
WebServer server(80);

// Redes Wi-Fi que o ESP32 vai criar
const char *ssid = "Catapulta_ESP32";
const char *password = "12345678";

// --- CÓDIGO DA INTERFACE DO CELULAR (HTML/JS) ---
const char HTML_INTERFACE[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
    <meta name="viewport" content="width=device-width, initial-scale=1">
    <meta charset="UTF-8">
    <style>
        body { font-family: Arial, sans-serif; text-align: center; background-color: #f4f4f4; padding: 20px; }
        h2 { color: #333; }
        .container { background: white; padding: 20px; border-radius: 10px; box-shadow: 0px 4px 10px rgba(0,0,0,0.1); display: inline-block; width: 90%; max-width: 400px; }
        .input-box { width: 80%; padding: 10px; font-size: 18px; margin: 15px 0; border: 1px solid #ccc; border-radius: 5px; text-align: center; }
        .btn { color: white; border: none; padding: 15px 30px; font-size: 18px; border-radius: 5px; cursor: pointer; width: 100%; font-weight: bold; margin-bottom: 10px; }
        .btn-armar { background-color: #f39c12; }
        .btn-armar:active { background-color: #e67e22; }
        .btn-lancar { background-color: #27ae60; }
        .btn-lancar:active { background-color: #2ecc71; }
        .status { margin-top: 15px; font-size: 14px; color: #777; font-weight: bold; }
    </style>
</head>
<body>
    <div class="container">
        <h2>Controle da Catapulta</h2>
        <p>Distância Alvo (em metros):</p>
        <input type="number" id="inputDistancia" class="input-box" step="0.1" min="0" placeholder="Ex: 1.5">
        
        <button class="btn btn-armar" onclick="armar()">ARMAR</button>
        <button class="btn btn-lancar" onclick="disparar()">LANÇAR</button>
        
        <div id="statusTxt" class="status">Desarmado (Sistema Pronto)</div>
    </div>

    <script>
        function armar() {
            let metros = document.getElementById("inputDistancia").value;
            if (metros === "" || metros < 0) {
                alert("Por favor, insira uma distância válida.");
                return;
            }
            document.getElementById("statusTxt").innerHTML = "Armando catapulta para " + metros + " m...";
            document.getElementById("statusTxt").style.color = "#f39c12"; // Amarelo
            fetch("/armar?metros=" + metros);
        }

        function disparar() {
            document.getElementById("statusTxt").innerHTML = "Lançando e reiniciando...";
            document.getElementById("statusTxt").style.color = "#27ae60"; // Verde
            fetch("/fire").then(() => {
                setTimeout(() => {
                    document.getElementById("inputDistancia").value = "";
                    document.getElementById("statusTxt").innerHTML = "Desarmado (Sistema Pronto)";
                    document.getElementById("statusTxt").style.color = "#e74c3c"; // Vermelho
                }, 4000); // Tempo estimado para o ciclo completo de reset
            });
        }
    </script>
</body>
</html>
)rawliteral";

// --- FUNÇÃO PARA CONTROLE DOS LEDS ---
void atualizarLeds(bool vermelho, bool amarelo, bool verde) {
  digitalWrite(PIN_LED_VERMELHO, vermelho ? HIGH : LOW);
  digitalWrite(PIN_LED_AMARELO, amarelo ? HIGH : LOW);
  digitalWrite(PIN_LED_VERDE, verde ? HIGH : LOW);
}

// --- FUNÇÕES DE MOVIMENTAÇÃO DOS MOTORES ---
void moverUmPasso(bool paraFrente) {
  
  if (paraFrente) {
    indicePasso = (indicePasso - 1 + 4) % 4; // Avança
  } else {
    indicePasso = (indicePasso + 1) % 4;     // Retorna
  }

  // Motor 1 
  digitalWrite(PIN_IN1, sequenciaPassos[indicePasso][0]);
  digitalWrite(PIN_IN2, sequenciaPassos[indicePasso][1]);
  digitalWrite(PIN_IN3, sequenciaPassos[indicePasso][2]);
  digitalWrite(PIN_IN4, sequenciaPassos[indicePasso][3]);

  // Motor 2 (Agora copia exatamente os mesmos passos do Motor 1)
  // Isso garante que fisicamente eles girem de forma oposta para girar o mesmo cilindro
  digitalWrite(PIN_IN1_M2, sequenciaPassos[indicePasso][0]);
  digitalWrite(PIN_IN2_M2, sequenciaPassos[indicePasso][1]);
  digitalWrite(PIN_IN3_M2, sequenciaPassos[indicePasso][2]);
  digitalWrite(PIN_IN4_M2, sequenciaPassos[indicePasso][3]);

  delay(TEMPO_PASSO);
}

void desligarBobinas() {
  digitalWrite(PIN_IN1, 0); digitalWrite(PIN_IN2, 0); digitalWrite(PIN_IN3, 0); digitalWrite(PIN_IN4, 0);
  digitalWrite(PIN_IN1_M2, 0); digitalWrite(PIN_IN2_M2, 0); digitalWrite(PIN_IN3_M2, 0); digitalWrite(PIN_IN4_M2, 0);
}

// --- ROTAS DO SERVIDOR WEB ---
void rotaRaiz() {
  server.send_P(200, "text/html", HTML_INTERFACE);
}

void rotaArmar() {
  if (server.hasArg("metros")) {
    float metros = server.arg("metros").toFloat();
    // Conversão: 1 metro = 1000 passos
    posicaoAlvo = (int)(metros * 1000.0); 
  }
  server.send(200, "text/plain", "OK");
}

void rotaDisparo() {
  server.send(200, "text/plain", "Disparando");
  
  // Acende a luz Verde indicando Lançamento
  atualizarLeds(false, false, true); 

  // 1. Abre o servo gatilho para liberar
  servoGatilho.write(ANGULO_ABERTO);
  delay(800); // Tempo para o servo completar o movimento físico
  
  // 2. Retorna os motores de passo para a posição inicial (0)
  while (posicaoAtual > 0) {
    moverUmPasso(false); // false move no sentido de retorno
    posicaoAtual--;
  }
  desligarBobinas(); // Evita aquecimento dos motores em repouso
  
  // 3. Fecha o servo gatilho novamente para o próximo ciclo
  servoGatilho.write(ANGULO_FECHADO);
  posicaoAlvo = 0; 
  
  // Retorna para a luz Vermelha (Desarmado)
  atualizarLeds(true, false, false); 
}

void setup() {
  // Configuração dos Pinos de Saída dos Motores
  pinMode(PIN_IN1, OUTPUT); pinMode(PIN_IN2, OUTPUT); pinMode(PIN_IN3, OUTPUT); pinMode(PIN_IN4, OUTPUT);
  pinMode(PIN_IN1_M2, OUTPUT); pinMode(PIN_IN2_M2, OUTPUT); pinMode(PIN_IN3_M2, OUTPUT); pinMode(PIN_IN4_M2, OUTPUT);
  
  // Configuração dos Pinos dos LEDs
  pinMode(PIN_LED_VERMELHO, OUTPUT);
  pinMode(PIN_LED_AMARELO, OUTPUT);
  pinMode(PIN_LED_VERDE, OUTPUT);
  
  // Inicia com o LED vermelho ligado (Desarmado)
  atualizarLeds(true, false, false);

  // Inicializa o Servo
  servoGatilho.attach(PIN_SERVO);
  servoGatilho.write(ANGULO_FECHADO); // Começa travado

  // Inicializa Wi-Fi em modo Access Point
  WiFi.softAP(ssid, password);
  
  // Define as rotas do servidor
  server.on("/", rotaRaiz);
  server.on("/armar", rotaArmar);
  server.on("/fire", rotaDisparo);
  server.begin();
}

void loop() {
  server.handleClient();

  // Se existe tensão (alvo maior que 0), altera o LED para Amarelo (Armando/Armado)
  if (posicaoAlvo > 0 && posicaoAtual != posicaoAlvo) {
    atualizarLeds(false, true, false); 
  }

  // Executa a movimentação dos motores
  if (posicaoAtual < posicaoAlvo) {
    moverUmPasso(true); // Avança tensionando
    posicaoAtual++;
  } 
  else if (posicaoAtual > posicaoAlvo) {
    moverUmPasso(false); // Recua se necessário
    posicaoAtual--;
  }
  else if (posicaoAtual == 0 && posicaoAlvo == 0) {
    desligarBobinas(); // Garante que não consuma energia na origem
  }
}