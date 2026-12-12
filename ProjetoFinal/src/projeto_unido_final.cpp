// Projeto Final - versão unida
// RFID + e-paper + joystick (main6.cpp)  +  fita de LED com o mapa do museu (led.cpp)  +  telescópio (main.cpp + config.h + constelacoes.h)

#include <Arduino.h>
#include <SPI.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <MQTT.h>
#include <time.h>
#include <MFRC522.h>
#include <GxEPD2_BW.h>
#include <QRCodeGFX.h>
#include <U8g2_for_Adafruit_GFX.h>
#include <GFButton.h>
#include <FastLED.h>
#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <AccelStepper.h>
#include "certificados.h"

const char* WIFI_REDE  = "LabIoT";
const char* WIFI_SENHA = "4n1m4l5@))!!";
const char* MQTT_LOGIN = "aula";
const char* MQTT_SENHA = "zowmad-tavQez";

// Endereço do Flask no notebook
const char* FLASK_URL = "http://IP_DO_NOTEBOOK:5000/api/configuracoes-esp";

// Chave de autenticação da API
const char* ESP32_API_KEY = "minha_chave_secreta_esp32_2026";

// Configurações MQTT recebidas do Flask (se a busca falhar, ficam esses valores padrão)
String mqttBrokerAtual = "mqtt.janks.dev.br";
int mqttPortaAtual = 8883;
String mqttLoginAtual = MQTT_LOGIN;
String mqttSenhaAtual = MQTT_SENHA;

const String TOPICO_CARTAO = "projeto-rfid/jv/cartao"; // Recebe o RFID do cartão
const String TOPICO_PESSOA = "projeto-rfid/jv/pessoa"; // Recebe o nome completo da pessoa com base no RFID dela
const String TOPICO_PEDIR_ATRACOES = "projeto-rfid/jv/atracoes/pedir"; // Envia a lista de atrações do banco, acontece logo quando liga o ESP
const String TOPICO_ATRACOES       = "projeto-rfid/jv/atracoes";       // Recebe id|nome|resumo de cada atração 
const String TOPICO_PEDIR_OBRAS    = "projeto-rfid/jv/obras/pedir";    // Mesma coisa que atracoes mas é chamado só quando usa joystick pra CIMA
const String TOPICO_OBRAS          = "projeto-rfid/jv/obras";          // Recebe id|nome|descricao da obra
const String TOPICO_LED_ADMIN     = "museu/admin";     // Recebe as atrações do mapa de LED (id, led, lotação, cor)
const String TOPICO_LED_VISITANTE = "museu/visitante"; // Recebe o modo da fita (idle, lotacao, achar, rota, historico)
const String TOPICO_ESTRELA       = "museu/estrela";   // Recebe o astro/constelação para apontar o telescópio

MFRC522 rfid(46, 17);

// Joystick digital (Teoria02): 1 = cima, 2 = baixo, 3 = esquerda, 4 = direita, 5 = centro
GFButton joystickCima(1);
GFButton joystickBaixo(2);
GFButton joystickEsquerda(3);
GFButton joystickDireita(4);
GFButton joystickCentro(5);  // botão central (confirmar o pino no laboratório)

// E-paper 2.9'' (296 x 128 com rotação 3)
U8G2_FOR_ADAFRUIT_GFX fontes;
GxEPD2_290_T94_V2 modeloTela(10, 14, 15, 16);
GxEPD2_BW<GxEPD2_290_T94_V2, GxEPD2_290_T94_V2::HEIGHT> tela(modeloTela);
QRCodeGFX qrcode(tela);  // Resumo08

WiFiClientSecure conexaoSegura;
MQTTClient mqtt(4096);  // buffer maior: a lista de obras chega numa mensagem só

bool mostrandoResultado = false;  // true enquanto o "Bem-vindo" / aviso está na tela
unsigned long instanteResultado = 0;
unsigned long instanteFrame = 0;

bool liberado = false;                     // só vira true depois de um cartão cadastrado
unsigned long instanteUltimoMovimento = 0; // última vez que mexeu no joystick
const unsigned long TEMPO_INATIVO = 30000; // 30 s sem mexer -> volta pra "Aproxime"

// QR code: segurar o centro do joystick por 5 s mostra o QR por 15 s
const char* LINK_SITE = "http://10.232.10.112:5000/publico";  // TROCAR pelo link certo
bool segurandoCentro = false;
unsigned long instanteApertouCentro = 0;
bool mostrandoQR = false;
unsigned long instanteQR = 0;


// ======================= Conexão com o site de configuração esp (vêm do banco) =======================

bool buscarConfiguracoesESP() {
  HTTPClient http;

  Serial.println("Buscando configuracoes no Flask...");

  http.begin(FLASK_URL);
  http.addHeader("X-API-Key", ESP32_API_KEY);

  int codigoResposta = http.GET();

  if (codigoResposta != 200) {
    Serial.print("Erro ao buscar configuracoes. Codigo: ");
    Serial.println(codigoResposta);
    http.end();
    return false;
  }

  String resposta = http.getString();
  JsonDocument dados;
  DeserializationError erro = deserializeJson(dados, resposta);

  if (erro) {
    Serial.println("Erro ao interpretar JSON do Flask.");
    http.end();
    return false;
  }

  if (dados["mqtt_broker"].isNull() ||
      dados["mqtt_porta"].isNull() ||
      dados["mqtt_usuario"].isNull() ||
      dados["mqtt_senha"].isNull()) {
    Serial.println("Configuracoes MQTT incompletas.");
    http.end();
    return false;
  }

  mqttBrokerAtual = dados["mqtt_broker"].as<String>();
  mqttPortaAtual  = dados["mqtt_porta"].as<int>();
  mqttLoginAtual  = dados["mqtt_usuario"].as<String>();
  mqttSenhaAtual  = dados["mqtt_senha"].as<String>();

  Serial.println("Configuracoes MQTT recebidas com sucesso!");
  Serial.print("Broker: ");
  Serial.println(mqttBrokerAtual);
  Serial.print("Porta: ");
  Serial.println(mqttPortaAtual);

  http.end();
  return true;
}


// ======================= Atrações e obras (vêm do banco) =======================

const int MAX_ITENS = 50;

// Lista de atrações
String atracaoIds[MAX_ITENS];
String atracaoNomes[MAX_ITENS];
String atracaoResumos[MAX_ITENS];
int quantidadeAtracoes = 0;
int atracaoAtual = 0;

// Obras da atração em que o usuário "entrou"
String obraIds[MAX_ITENS];  // aqui vem o id da atração (só pra usar o mesmo formato)
String obraNomes[MAX_ITENS];
String obraDescricoes[MAX_ITENS];
int quantidadeObras = 0;
int obraAtual = 0;

bool vendoObras = false;      // false = navegando atrações, true = navegando obras
bool esperandoObras = false;  // pediu as obras e o Node-RED ainda não respondeu

// O Node-RED manda tudo num texto só, um item por linha, nos dois casos:
// "id|nome|descrição\nid|nome|descrição\n..."
// Preenche os 3 vetores e devolve quantos itens leu.
int carregarLista(String texto, String ids[], String nomes[], String descricoes[]) {
  int quantidade = 0;
  texto.trim();
  while (texto.length() > 0 && quantidade < MAX_ITENS) {
    int fimLinha = texto.indexOf('\n');
    if (fimLinha == -1) fimLinha = texto.length();
    String linha = texto.substring(0, fimLinha);
    texto = texto.substring(fimLinha + 1);

    int barra1 = linha.indexOf('|');
    int barra2 = linha.indexOf('|', barra1 + 1);
    if (barra1 == -1 || barra2 == -1) continue;  // linha mal formada: ignora
    ids[quantidade]        = linha.substring(0, barra1);
    nomes[quantidade]      = linha.substring(barra1 + 1, barra2);
    descricoes[quantidade] = linha.substring(barra2 + 1);
    quantidade++;
  }
  return quantidade;
}


// ======================= Fita de LED (código do led.cpp) =======================

#define PINO_DADOS 18  // no led.cpp era 16, mas o 16 já é o BUSY do e-paper
#define NUM_LEDS 98
#define LED_JUNCAO 12
#define MAX_ATRACOES 50
#define VELOCIDADE 120
#define TAMANHO_RASTRO 80
#define MAX_HISTORICO 50
#define PAUSA_PARADA 6
#define TEMPO_INATIVIDADE 30000

#define MODO_IDLE 0
#define MODO_ACHAR 1
#define MODO_LOTACAO 2
#define MODO_ROTA 3
#define MODO_HISTORICO 4

CRGB leds[NUM_LEDS];

struct Atracao {
    int id;
    String nome;
    int led;
    int lotacao;
    CRGB cor;
};

Atracao atracoes[MAX_ATRACOES] = {
    {0, "Entrada", 0, 0, CRGB::Green}
};
int paradasHistorico[MAX_HISTORICO];

int modoAtual = MODO_IDLE;
int totalAtracoes = 1;
int totalParadas = 0;
int atracaoEscolhida = 0;
int atracaoOrigem = 0;
int atracaoDestino = 0;
int ledAtual = 0;
int paradaAtual = 0;
int contPausa = 0;

unsigned long tempoAnterior = 0;
unsigned long ultimaInteracao = 0;
bool pisca = false;

int buscarAtracaoPorId(int id) {
    if (id < 0) return -1;
    for (int i = 0; i < totalAtracoes; i++) {
        if (atracoes[i].id == id) {
            return i;
        }
    }
    return -1;
}

CRGB escolherCor(String nomeCor) {
    nomeCor.trim();
    nomeCor.toLowerCase();
    if (nomeCor == "vermelho") return CRGB::Red;
    if (nomeCor == "laranja") return CRGB::OrangeRed;
    if (nomeCor == "amarelo") return CRGB::Gold;
    if (nomeCor == "limao") return CRGB::Chartreuse;
    if (nomeCor == "verde") return CRGB::Green;
    if (nomeCor == "turquesa") return CRGB::SpringGreen;
    if (nomeCor == "ciano") return CRGB::Cyan;
    if (nomeCor == "celeste") return CRGB::DodgerBlue;
    if (nomeCor == "azul") return CRGB::Blue;
    if (nomeCor == "roxo") return CRGB::Indigo;
    if (nomeCor == "magenta") return CRGB::Magenta;
    if (nomeCor == "rosa") return CRGB::HotPink;
    return CRGB::White;
}

int proximoLed(int atual, int destino) {
    if (atual == destino) return atual;

    if (atual < LED_JUNCAO) {
        return (atual < destino) ? (atual + 1) : (atual - 1);
    }

    if (atual == LED_JUNCAO && destino < LED_JUNCAO) {
        return atual - 1;
    }

    int alvoAnel = (destino < LED_JUNCAO) ? LED_JUNCAO : destino;
    int tamAnel = NUM_LEDS - LED_JUNCAO;
    int distSubindo = (alvoAnel - atual + tamAnel) % tamAnel;
    int distCaindo = tamAnel - distSubindo;

    if (distSubindo <= distCaindo) {
        return (atual == NUM_LEDS - 1) ? LED_JUNCAO : (atual + 1);
    } else {
        return (atual == LED_JUNCAO) ? (NUM_LEDS - 1) : (atual - 1);
    }
}

void atualizarAtracoesJson(String textoJson) {
    JsonDocument dados;
    deserializeJson(dados, textoJson);
    if (!dados.is<JsonArray>()) return;

    atracoes[0] = {0, "Entrada", 0, 0, CRGB::Green};
    totalAtracoes = 1;
    for (int i = 0; i < (int)dados.size() && totalAtracoes < MAX_ATRACOES; i++) {
        int id = dados[i]["id"] | -1;
        int led = dados[i]["led"] | -1;
        if (id > 0 && led > 0 && led < NUM_LEDS) {
            atracoes[totalAtracoes].id = id;
            atracoes[totalAtracoes].nome = String(dados[i]["nome"] | "");
            atracoes[totalAtracoes].led = led;
            atracoes[totalAtracoes].lotacao = constrain((int)(dados[i]["lotacao"] | 0), 0, 100);
            atracoes[totalAtracoes].cor = escolherCor(String(dados[i]["cor"] | "branco"));
            totalAtracoes++;
        }
    }
    modoAtual = MODO_IDLE;
}

void processarVisitanteJson(String textoJson) {
    JsonDocument dados;
    deserializeJson(dados, textoJson);

    String modo = String(dados["modo"] | "");
    modo.trim();
    modo.toLowerCase();

    if (modo == "idle") {
        modoAtual = MODO_IDLE;
        Serial.println("Modo padrao ativado.");
    }
    else if (modo == "lotacao") {
        modoAtual = MODO_LOTACAO;
        ultimaInteracao = millis();
        Serial.println("Exibindo lotacao das atracoes.");
    }
    else if (modo == "achar") {
        int idx = buscarAtracaoPorId(dados["id"] | -1);
        if (idx != -1) {
            atracaoEscolhida = idx;
            modoAtual = MODO_ACHAR;
            ultimaInteracao = millis();
            Serial.print("Localizando: ");
            Serial.println(atracoes[idx].nome);
        }
    }
    else if (modo == "rota") {
        int idxOrig = buscarAtracaoPorId(dados["origem"] | -1);
        int idxDest = buscarAtracaoPorId(dados["destino"] | -1);

        if (idxOrig != -1 && idxDest != -1) {
            atracaoOrigem = idxOrig;
            atracaoDestino = idxDest;
            ledAtual = atracoes[idxOrig].led;
            modoAtual = MODO_ROTA;
            ultimaInteracao = millis();
            Serial.print("Rota: ");
            Serial.print(atracoes[idxOrig].nome);
            Serial.print(" -> ");
            Serial.println(atracoes[idxDest].nome);
        }
    }
    else if (modo == "historico") {
        if (!dados["paradas"].is<JsonArray>()) return;

        totalParadas = 0;
        for (int i = 0; i < (int)dados["paradas"].size() && totalParadas < MAX_HISTORICO; i++) {
            int idx = buscarAtracaoPorId(dados["paradas"][i] | -1);
            if (idx == -1) continue;
            if (totalParadas > 0 && paradasHistorico[totalParadas - 1] == idx) continue;

            paradasHistorico[totalParadas] = idx;
            totalParadas++;
        }

        if (totalParadas > 0) {
            paradaAtual = totalParadas;
            modoAtual = MODO_HISTORICO;
            ultimaInteracao = millis();
            Serial.println("Reproduzindo historico do visitante.");
        }
    }
}

void animarIdle() {
    for (int i = 0; i < NUM_LEDS; i++) {
        leds[i] = CRGB(0, 5, 15);
    }
    for (int i = 0; i < totalAtracoes; i++) {
        leds[atracoes[i].led] = atracoes[i].cor;
    }
}

void animarAchar() {
    FastLED.clear();
    int pos = atracoes[atracaoEscolhida].led;
    if (pisca) {
        leds[pos] = atracoes[atracaoEscolhida].cor;
        if (pos > 0) {
            leds[pos - 1] = CRGB(20, 20, 20);
        }
        if (pos < NUM_LEDS - 1) {
            leds[pos + 1] = CRGB(20, 20, 20);
        }
        if (pos == LED_JUNCAO) {
            leds[NUM_LEDS - 1] = CRGB(20, 20, 20);
        }
        if (pos == NUM_LEDS - 1) {
            leds[LED_JUNCAO] = CRGB(20, 20, 20);
        }
    }
}

void animarLotacao() {
    FastLED.clear();
    for (int i = 1; i < totalAtracoes; i++) {
        int pos = atracoes[i].led;
        int lot = atracoes[i].lotacao;

        if (lot < 40) {
            leds[pos] = CRGB::Green;
        } else if (lot < 75) {
            leds[pos] = CRGB::Yellow;
        } else {
            leds[pos] = pisca ? CRGB::Red : CRGB(40, 0, 0);
        }
    }
}

void animarRota() {
    FastLED.clear();

    int ledOrigem = atracoes[atracaoOrigem].led;
    int ledDestino = atracoes[atracaoDestino].led;

    for (int i = ledOrigem; i != ledDestino; i = proximoLed(i, ledDestino)) {
        leds[i] = CRGB(0, 10, 30);
    }

    leds[ledOrigem] = CRGB::Green;
    leds[ledDestino] = CRGB::Gold;
    leds[ledAtual] = CRGB::White;

    if (ledAtual == ledDestino) {
        ledAtual = ledOrigem;
    } else {
        ledAtual = proximoLed(ledAtual, ledDestino);
    }
}

void animarHistorico() {
    if (paradaAtual >= totalParadas) {
        FastLED.clear();
        paradaAtual = 0;
        ledAtual = atracoes[paradasHistorico[0]].led;
        contPausa = PAUSA_PARADA;
    }

    fadeToBlackBy(leds, NUM_LEDS, TAMANHO_RASTRO);

    int ultimaVisitada = (contPausa > 0) ? paradaAtual : paradaAtual - 1;
    for (int i = 0; i <= ultimaVisitada; i++) {
        int idx = paradasHistorico[i];
        leds[atracoes[idx].led] = atracoes[idx].cor;
    }

    int ledAlvo = atracoes[paradasHistorico[paradaAtual]].led;

    if (contPausa > 0) {
        if (contPausa > PAUSA_PARADA - 2) {
            leds[ledAlvo] = CRGB::White;
        }
        contPausa--;
        if (contPausa == 0) {
            paradaAtual++;
        }
    } else {
        ledAtual = proximoLed(ledAtual, ledAlvo);

        if (ledAtual == ledAlvo) {
            leds[ledAlvo] = CRGB::White;
            contPausa = PAUSA_PARADA - 1;
        } else {
            leds[ledAtual] = CRGB::Cyan;
        }
    }
}


// ======================= Telescópio / Estrelas (config.h + constelacoes.h + main.cpp) =======================

// Local do observatorio. Valores do Rio de Janeiro: ajuste para o local real.
const double LATITUDE = -22.98;   // graus; sul e negativo
const double LONGITUDE = -43.23;  // graus; oeste e negativo
const double ALTITUDE_KM = 0.03;  // altitude acima do nivel do mar, em quilometros

// Motor de passo da base (28BYJ-48 + ULN2003): pinos ligados em IN1..IN4,
// os mesmos do testemotor.cpp
const int PINOS_MOTOR[4] = {35, 36, 37, 38};
const long PASSOS_POR_VOLTA = 4096;   // meio-passo, reducao ~64:1
const float RPM_BASE = 10;            // 1 a 15; acima disso o motor perde passos
const float ACELERACAO_BASE = 400;    // passos/s^2; menor = arranque e parada mais suaves

// Servo da inclinacao (elevacao), montado em cima da base.
// No ESP32-S3 os pinos 19 e 20 sao a USB: nao use.
const int PINO_INCLINACAO = 6;

// Largura do pulso, em microssegundos, para 0 e 180 graus.
// Ajuste ate o servo girar 180 graus de verdade.
const int PULSO_MINIMO = 500;
const int PULSO_MAXIMO = 2400;

// Calibracao (veja o roteiro no README.md)
const double AZIMUTE_DO_ZERO = 0;     // azimute real para onde a base aponta em 0 grau (0 a 360)
const bool INVERTER_BASE = false;     // true se a base girar no sentido anti-horario
const double AJUSTE_INCLINACAO = 0;   // graus somados ao servo da inclinacao

// Tempo entre uma consulta e a seguinte, em milissegundos (60000 = 60 segundos)
const unsigned long INTERVALO_CONSULTA = 60000;

// Devolve azimute e elevacao da constelacao agora, ou false se o nome nao for do zodiaco.
bool posicaoDaConstelacao(String nome, double &azimute, double &elevacao) {
  double ascensaoReta, declinacao;  // horas (0 a 24) e graus (-90 a +90)
  if      (nome == "aries")       { ascensaoReta =  2.12; declinacao =  23.46; }  // Hamal
  else if (nome == "touro")       { ascensaoReta =  4.60; declinacao =  16.51; }  // Aldebaran
  else if (nome == "gemeos")      { ascensaoReta =  7.76; declinacao =  28.03; }  // Pollux
  else if (nome == "cancer")      { ascensaoReta =  8.28; declinacao =   9.19; }  // Tarf
  else if (nome == "leao")        { ascensaoReta = 10.14; declinacao =  11.97; }  // Regulus
  else if (nome == "virgem")      { ascensaoReta = 13.42; declinacao = -11.16; }  // Spica
  else if (nome == "libra")       { ascensaoReta = 15.28; declinacao =  -9.38; }  // Zubeneschamali
  else if (nome == "escorpiao")   { ascensaoReta = 16.49; declinacao = -26.43; }  // Antares
  else if (nome == "sagitario")   { ascensaoReta = 18.40; declinacao = -34.38; }  // Kaus Australis
  else if (nome == "capricornio") { ascensaoReta = 21.78; declinacao = -16.13; }  // Deneb Algedi
  else if (nome == "aquario")     { ascensaoReta = 21.53; declinacao =  -5.57; }  // Sadalsuud
  else if (nome == "peixes")      { ascensaoReta =  1.52; declinacao =  15.35; }  // Alpherg
  else if (nome == "cruzeiro do sul") { ascensaoReta = 12.44; declinacao = -63.10; }  // Acrux (nao e do zodiaco)
  else return false;

  // Quanto o ceu ja girou (tempo sideral local, em graus)
  double diaJuliano = time(nullptr) / 86400.0 + 2440587.5;
  double tempoSideral = 280.46061837 + 360.98564736629 * (diaJuliano - 2451545.0) + LONGITUDE;

  // Quanto a estrela ja passou da linha norte-sul (1 hora = 15 graus)
  double h = radians(fmod(tempoSideral - ascensaoReta * 15.0, 360.0));
  double lat = radians(LATITUDE);
  double dec = radians(declinacao);

  elevacao = degrees(asin(sin(dec) * sin(lat) + cos(dec) * cos(lat) * cos(h)));
  azimute = degrees(atan2(-cos(dec) * sin(h), sin(dec) * cos(lat) - cos(dec) * sin(lat) * cos(h)));
  azimute = fmod(azimute + 360.0, 360.0);  // 0 a 360, a partir do norte, sentido horario
  return true;
}

void sincronizarRelogio();
void lerSerial();
void executarComando(String comando);
void girarManualmente(double graus);
void escolherAlvo(String nome);
String codigoDoAlvo(String nome);
void acompanharAlvo();
String consultarHorizons();
String montarUrl();
double lerCampo(String linha, int numeroDoCampo);
void apontar(double azimute, double elevacao);
void moverBase(double anguloBase);
void atualizarBase();
void moverInclinacao(double anguloInclinacao);

// A mensagem chega em JSON, por exemplo {"modo": "estrela", "estrela": "Cruzeiro do Sul"}.
// O modo e sempre "estrela": so o campo "estrela" e usado, e o alvo e escolhido na hora.
void processarEstrelaJson(String &conteudo) {
  JsonDocument json;
  if (deserializeJson(json, conteudo)) {  // devolve um erro se o texto nao for JSON valido
    Serial.println("MQTT: mensagem invalida: " + conteudo);
    return;
  }
  String nome = json["estrela"] | "";  // "" se o campo nao existir
  nome.trim();
  nome.toLowerCase();
  if (nome == "") {
    Serial.println("MQTT: mensagem sem o campo \"estrela\": " + conteudo);
    return;
  }
  escolherAlvo(nome);
}

AccelStepper base(AccelStepper::HALF4WIRE,
                  PINOS_MOTOR[INVERTER_BASE ? 3 : 0],
                  PINOS_MOTOR[INVERTER_BASE ? 1 : 2],
                  PINOS_MOTOR[INVERTER_BASE ? 2 : 1],
                  PINOS_MOTOR[INVERTER_BASE ? 0 : 3]);

bool bobinasLigadas = false;      // true enquanto a base esta se movendo

const int FREQUENCIA_SERVO = 50;                       // Hz
const int PERIODO_SERVO = 1000000 / FREQUENCIA_SERVO;  // 20000 microssegundos
const int RESOLUCAO_SERVO = 14;                        // bits: 16384 niveis por periodo (maximo do S3 a 50 Hz)

String alvo = "";
unsigned long ultimaConsulta = 0;

void sincronizarRelogio() {
  configTzTime("<-03>3", "a.ntp.br", "pool.ntp.org");
  Serial.print("Sincronizando o relogio");
  while (time(nullptr) < 1700000000) {
    delay(500);
    Serial.print(".");
  }
  Serial.println(" sincronizado.");
}

void lerSerial() {
  if (!Serial.available()) {
    return;
  }
  executarComando(Serial.readStringUntil('\n'));
}

bool esperandoGraus = false;  // true depois de um "girar" sem numero: a proxima linha sao os graus

// Executa um comando, venha ele da Serial ou do MQTT
void executarComando(String comando) {
  comando.trim();                    // tira espacos e o '\r' do fim da linha
  comando.toLowerCase();             // aceita maiusculas e minusculas
  if (comando == "") {
    return;
  }

  if (esperandoGraus) {
    // A linha anterior foi "girar": esta deve ser o numero de graus
    esperandoGraus = false;
    char primeiro = comando[0];
    if (isDigit(primeiro) || primeiro == '-' || primeiro == '+' || primeiro == '.') {
      girarManualmente(comando.toDouble());
    } else {
      Serial.println("Nao e um numero; girar cancelado.");
    }
  } else if (comando == "zero") {
    alvo = "";
    base.setCurrentPosition(0);  // tambem para a base, se estiver andando
    Serial.println("Posicao atual da base definida como zero.");
  } else if (comando == "norte") {
    // Aponta para o norte (azimute 0), com o ponteiro deitado no horizonte.
    // Serve para conferir a calibracao: o ponteiro deve apontar para o norte verdadeiro.
    alvo = "";  // para de acompanhar o alvo
    Serial.println("Apontando para o norte, no horizonte.");
    apontar(0, 0);
  } else if (comando == "girar") {
    esperandoGraus = true;
    Serial.println("Quantos graus? (negativo gira para o outro lado)");
  } else if (comando.startsWith("girar ")) {
    girarManualmente(comando.substring(6).toDouble());  // tira o "girar " do comeco
  } else {
    escolherAlvo(comando);
  }
  Serial.println(comando);
}

// Comando "girar 15" (ou "girar" e depois "15"): gira a base 15 graus a partir de onde esta.
// Serve para alinhar o ponteiro antes de usar o comando "zero".
void girarManualmente(double graus) {
  alvo = "";
  Serial.println("Girando a base " + String(graus, 1) + " graus");
  base.enableOutputs();
  bobinasLigadas = true;
  base.move(lround(graus * PASSOS_POR_VOLTA / 360.0));  // relativo a posicao atual
}

void escolherAlvo(String nome) {
  if (codigoDoAlvo(nome) == "") {
    Serial.println("Alvo desconhecido: " + nome);
    return;
  }
  alvo = nome; // o alvo e uma variavel global, usada no loop() para decidir se deve consultar a API
  acompanharAlvo();  // consulta imediatamente; as proximas vem a cada intervalo
}

String codigoDoAlvo(String nome) {
  //Precisamos depois fazer com que ele consulte de um dicionário ou um SQLite com os nomes e codigos dos planetas, lua, etc.
  if (nome == "mercurio") return "199";
  if (nome == "venus") return "299";
  if (nome == "lua") return "301";
  if (nome == "marte") return "499";
  if (nome == "jupiter") return "599";
  if (nome == "saturno") return "699";
  if (nome == "urano") return "799";
  if (nome == "netuno") return "899";
  return nome; //segundo o Claude ele também funciona por nome mas pode retornar erro 
}

void acompanharAlvo() {
  ultimaConsulta = millis();
  double azimute, elevacao;

  // Constelacao: calcula aqui mesmo (a API Horizons nao tem estrelas).
  if (!posicaoDaConstelacao(alvo, azimute, elevacao)) {
    String linha = consultarHorizons();
    if (linha == "") {
      return;  // o erro ja foi mostrado; tenta de novo no proximo ciclo
    }
    azimute = lerCampo(linha, 3);
    elevacao = lerCampo(linha, 4);
  }
  Serial.println("Alvo: " + alvo + ", azimute " + String(azimute, 2) + ", elevacao " + String(elevacao, 2));

  if (elevacao < 0) {
    Serial.println("Abaixo da linha do horizonte.");
    elevacao = 0;
  }
  apontar(azimute, elevacao);
}

String consultarHorizons() {
  WiFiClientSecure cliente;
  cliente.setInsecure();  // ATENCAO: o certificado do servidor NAO e verificado
  HTTPClient http;
  http.begin(cliente, montarUrl());
  int codigo = http.GET();
  String resposta = http.getString();
  http.end();

  // A API pode responder 200 mesmo com erro; por isso conferimos o $$SOE tambem
  int inicio = resposta.indexOf("$$SOE");
  if (codigo != 200 || inicio < 0) {
    Serial.println("Erro na consulta (codigo " + String(codigo) + "). Resposta:");
    Serial.println(resposta);
    return "";
  }
  int fim = resposta.indexOf("$$EOE");
  return resposta.substring(inicio + 5, fim);  // 5 = tamanho de "$$SOE"
}

// Monta o endereco da consulta. %27 e a aspa simples escrita dentro de uma URL.
String montarUrl() {
  double diaJuliano = time(nullptr) / 86400.0 + 2440587.5;

  String url = "https://ssd.jpl.nasa.gov/api/horizons.api?format=text";//url base
  url += "&COMMAND=%27" + codigoDoAlvo(alvo) + "%27";  //codigo do planeta
  url += "&CENTER=%27coord@399%27";  // observador num ponto da superficie da Terra
  url += "&SITE_COORD=%27" + String(LONGITUDE, 4) + "," + String(LATITUDE, 4) + "," + String(ALTITUDE_KM, 3) + "%27"; //posicao do rio de janeiro
  url += "&TLIST=%27" + String(diaJuliano, 6) + "%27";//data em que queremos a posicao do planeta
  url += "&QUANTITIES=%274%27";  // queremos azimute e elevacao entao usamos o codigo 4
  url += "&CSV_FORMAT=YES&OBJ_DATA=NO";//queremos a resposta em CSV e sem dados extras
  return url;
}

double lerCampo(String linha, int numeroDoCampo) {
  int inicio = 0;
  for (int i = 0; i < numeroDoCampo; i++) {
    inicio = linha.indexOf(',', inicio) + 1;  // pula para depois da proxima virgula
  }
  int fim = linha.indexOf(',', inicio);
  return linha.substring(inicio, fim).toDouble();  // toDouble ignora os espacos antes do numero
}

void apontar(double azimute, double elevacao) {
  double anguloBase = fmod(azimute - AZIMUTE_DO_ZERO + 360, 360);

  // O motor de passo da volta completa, entao a inclinacao so precisa de 0 a 90
  moverBase(anguloBase);
  moverInclinacao(elevacao);  // o servo vai direto para o angulo pelo PWM
}

// Define o destino da base (0 a 360 graus, medido a partir do zero) e volta na hora;
// o movimento acontece aos poucos, a cada chamada de atualizarBase().
void moverBase(double anguloBase) {
  long destino = lround(anguloBase * PASSOS_POR_VOLTA / 360.0) % PASSOS_POR_VOLTA;
  Serial.println("Base: " + String(anguloBase, 1) + " graus");
  base.enableOutputs(); 
  bobinasLigadas = true;
  base.moveTo(destino);  // posicao absoluta; a biblioteca calcula sentido e rampa
}

void atualizarBase() {
  base.run();  // no maximo um passo (ou nenhum, se ainda nao for hora)
  //Esta funçãõ está religando as bobinas caso estejam desligasdas antes

  if (base.isRunning()) {
    return;
  }

  // Daqui para baixo so roda com a base parada no destino

  if (bobinasLigadas) {
    // parado, o motor nao precisa de corrente (a caixa de reducao segura)
    // e assim o motor e o driver nao esquentam
    base.disableOutputs();
    bobinasLigadas = false;
  }
}

void moverInclinacao(double anguloInclinacao) {
  double destino = constrain(anguloInclinacao + AJUSTE_INCLINACAO, 0.0, 180.0);
  Serial.println("Inclinacao: " + String(destino, 1) + " graus");

  double pulso = PULSO_MINIMO + (PULSO_MAXIMO - PULSO_MINIMO) * destino / 180.0;  // microssegundos
  uint32_t duty = lround(pulso * (1 << RESOLUCAO_SERVO) / PERIODO_SERVO);
  ledcWrite(PINO_INCLINACAO, duty);
}


// ======================= Utilidades =======================


// "Joao Vitor Silva" -> "JS"
String iniciais(String nome) {
  return nome.substring(0, 1);
}

void escreverCentralizado(String texto, int centroX, int baseY) {
  fontes.setCursor(centroX - fontes.getUTF8Width(texto.c_str()) / 2, baseY);
  fontes.print(texto);
}

void corTexto(uint16_t frente, uint16_t fundo) {
  fontes.setFontMode(1);
  fontes.setForegroundColor(frente);
  fontes.setBackgroundColor(fundo);
}

// Escreve o texto quebrando nas palavras para caber na largura (em pixels).
// Usa a fonte que estiver ativa. Para depois de maxLinhas.
void escreverComQuebra(String texto, int x, int y, int largura, int alturaLinha, int maxLinhas) {
  String linha = "";
  int linhasEscritas = 0;
  texto += " ";  // garante que a última palavra também termina em espaço
  int inicio = 0;

  while (inicio < (int)texto.length() && linhasEscritas < maxLinhas) {
    int espaco = texto.indexOf(' ', inicio);
    String palavra = texto.substring(inicio, espaco);
    inicio = espaco + 1;

    String tentativa = (linha.length() == 0) ? palavra : linha + " " + palavra;
    if (fontes.getUTF8Width(tentativa.c_str()) <= largura) {
      linha = tentativa;  // ainda cabe: continua juntando
    } else {
      fontes.setCursor(x, y + linhasEscritas * alturaLinha);
      fontes.print(linha);  // não cabe: escreve a linha e começa outra
      linhasEscritas++;
      linha = palavra;
    }
  }
  if (linhasEscritas < maxLinhas && linha.length() > 0) {
    fontes.setCursor(x, y + linhasEscritas * alturaLinha);
    fontes.print(linha);
  }
}

String lerRFID() {  // gera "47 AC CE B1", igual ao banco
  String id = "";
  for (byte i = 0; i < rfid.uid.size; i++) {
    if (i > 0) id += " ";
    if (rfid.uid.uidByte[i] < 0x10) id += "0";
    id += String(rfid.uid.uidByte[i], HEX);
  }
  id.toUpperCase();
  return id;
}


// ======================= Telas =======================

void desenharTelaEspera() {
  tela.fillScreen(GxEPD_WHITE);

  // cartão com chip
  tela.drawRoundRect(14, 42, 58, 38, 5, GxEPD_BLACK);
  tela.fillRoundRect(22, 52, 13, 10, 2, GxEPD_BLACK);

  corTexto(GxEPD_BLACK, GxEPD_WHITE);
  fontes.setFont(u8g2_font_helvB18_te);
  fontes.setCursor(124, 60);
  fontes.print("Aproxime");
  fontes.setCursor(124, 88);
  fontes.print("seu cartão");
}

void mostrarTelaEspera() {
  desenharTelaEspera();
  tela.display(true);  // refresh completo: limpa o "fantasma" da tela anterior
}

void mostrarBoasVindas(String nome) {
  tela.fillScreen(GxEPD_WHITE);

  // painel da esquerda com as iniciais
  tela.fillRect(0, 0, 100, 128, GxEPD_BLACK);
  tela.fillCircle(50, 54, 34, GxEPD_WHITE);
  corTexto(GxEPD_BLACK, GxEPD_WHITE);
  fontes.setFont(u8g2_font_helvB24_te);
  escreverCentralizado(iniciais(nome), 50, 66);

  corTexto(GxEPD_WHITE, GxEPD_BLACK);
  fontes.setFont(u8g2_font_helvB10_te);

  // lado direito
  corTexto(GxEPD_BLACK, GxEPD_WHITE);
  fontes.setFont(u8g2_font_helvB14_te);
  fontes.setCursor(112, 40);
  fontes.print("Bem-vindo(a),");
  fontes.setCursor(112, 75);
  fontes.print(nome);

  fontes.setFont(u8g2_font_helvB08_te);
  fontes.setCursor(112, 115);
  fontes.print("Acesso liberado");

  tela.display(true);
}

void mostrarNaoCadastrado() {
  tela.fillScreen(GxEPD_WHITE);

  // painel da esquerda com um X
  tela.fillRect(0, 0, 100, 128, GxEPD_BLACK);
  for (int d = -2; d <= 2; d++) {
    tela.drawLine(38 + d, 48, 62 + d, 72, GxEPD_WHITE);
    tela.drawLine(62 + d, 48, 38 + d, 72, GxEPD_WHITE);
  }

  corTexto(GxEPD_BLACK, GxEPD_WHITE);
  fontes.setFont(u8g2_font_helvB18_te);
  fontes.setCursor(112, 50);
  fontes.print("Cartão não");
  fontes.setCursor(112, 78);
  fontes.print("cadastrado");

  tela.display(true);
}


void mostrarMensagem(String texto) {
  tela.fillScreen(GxEPD_WHITE);
  corTexto(GxEPD_BLACK, GxEPD_WHITE);
  fontes.setFont(u8g2_font_helvB14_te);
  escreverCentralizado(texto, 148, 70);
  tela.display(true);
}

void mostrarQRCode() {
  tela.fillScreen(GxEPD_WHITE);
  qrcode.setScale(3);
  qrcode.draw(LINK_SITE, 14, 14);

  corTexto(GxEPD_BLACK, GxEPD_WHITE);
  fontes.setFont(u8g2_font_helvB14_te);
  escreverComQuebra("Acesse o nosso site", 130, 55, 156, 24, 3);

  tela.display(true);
  mostrandoQR = true;
  instanteQR = millis();
}

// Desenha um item (atração ou obra): título, contador no canto e descrição
void mostrarItem(String titulo, String descricao, String contador) {
  tela.fillScreen(GxEPD_WHITE);
  corTexto(GxEPD_BLACK, GxEPD_WHITE);

  fontes.setFont(u8g2_font_helvB14_te);
  fontes.setCursor(10, 26);
  fontes.print(titulo);

  fontes.setFont(u8g2_font_helvR08_te);
  fontes.setCursor(286 - fontes.getUTF8Width(contador.c_str()), 12);
  fontes.print(contador);

  tela.drawLine(10, 34, 286, 34, GxEPD_BLACK);

  // descrição quebrada em até 5 linhas
  fontes.setFont(u8g2_font_helvR10_te);
  escreverComQuebra(descricao, 10, 54, 276, 16, 5);

  tela.display(true);
}

// Mostra o que estiver selecionado agora (atração ou obra)
void mostrarTelaAtual() {
  if (!vendoObras) {
    if (quantidadeAtracoes == 0) { mostrarMensagem("Carregando atrações..."); return; }
    String contador = String(atracaoAtual + 1) + "/" + String(quantidadeAtracoes);
    mostrarItem(atracaoNomes[atracaoAtual], atracaoResumos[atracaoAtual], contador);
  } else {
    if (esperandoObras)       { mostrarMensagem("Carregando obras..."); return; }
    if (quantidadeObras == 0) { mostrarMensagem("Nenhuma obra aqui"); return; }
    String contador = "Obra " + String(obraAtual + 1) + "/" + String(quantidadeObras);
    mostrarItem(obraNomes[obraAtual], obraDescricoes[obraAtual], contador);
  }
}

// Anda +1 ou -1 na lista que estiver aberta, dando a volta no fim
void andar(int passo) {
  if (!liberado) return;
  instanteUltimoMovimento = millis();
  if (!vendoObras) {
    if (quantidadeAtracoes == 0) return;
    atracaoAtual = atracaoAtual + passo;
    if (atracaoAtual < 0) atracaoAtual = quantidadeAtracoes - 1;  // passou do começo: vai pro fim
    if (atracaoAtual >= quantidadeAtracoes) atracaoAtual = 0;     // passou do fim: volta pro começo
  } else {
    if (quantidadeObras == 0) return;
    obraAtual = obraAtual + passo;
    if (obraAtual < 0) obraAtual = quantidadeObras - 1;
    if (obraAtual >= quantidadeObras) obraAtual = 0;
  }
  mostrarTelaAtual();
}

void irParaEsquerda(GFButton &botao) { 
  andar(-1); 
}
void irParaDireita(GFButton &botao)  { 
  andar(+1); 
}

// Cima: entra na atração e pede as obras dela ao Node-RED
void entrarNaAtracao(GFButton &botao) {
  if (!liberado || vendoObras || quantidadeAtracoes == 0) return;
  instanteUltimoMovimento = millis();
  vendoObras = true;
  esperandoObras = true;
  quantidadeObras = 0;
  obraAtual = 0;
  mqtt.publish(TOPICO_PEDIR_OBRAS, atracaoNomes[atracaoAtual]);
  mostrarTelaAtual();  // "Carregando obras..."
}

// Baixo:
//  - nas obras: sai e volta pra atração em que estava
//  - nas atrações: põe a fita de LED no modo idle
void apertouBaixo(GFButton &botao) {
  if (!liberado) return;
  instanteUltimoMovimento = millis();

  if (vendoObras) {
    vendoObras = false;
    esperandoObras = false;
    mostrarTelaAtual();
  } else {
    modoAtual = MODO_IDLE;
    Serial.println("Joystick baixo: fita de LED no modo idle.");
  }
}

// Centro: só funciona na tela das atrações.
// Acende na fita de LED a atração que está na tela (modo "achar" do led.cpp)
void escolherObra(GFButton &botao) {
  if (!liberado || vendoObras || quantidadeAtracoes == 0) return;
  instanteUltimoMovimento = millis();
  int idx = buscarAtracaoPorId(atracaoIds[atracaoAtual].toInt());
  if (idx == -1) {
    Serial.println("Atração sem LED cadastrado: " + atracaoNomes[atracaoAtual]);
    return;
  }
  atracaoEscolhida = idx;
  modoAtual = MODO_ACHAR;
  ultimaInteracao = millis();
  Serial.println("Localizando no mapa: " + atracaoNomes[atracaoAtual]);
}


// ======================= WiFi / MQTT =======================

void recebeuMensagem(String topico, String nome) {
  // mensagens da fita de LED e do telescópio
  if (topico == TOPICO_LED_ADMIN)     { atualizarAtracoesJson(nome); return; }
  if (topico == TOPICO_LED_VISITANTE) { processarVisitanteJson(nome); return; }
  if (topico == TOPICO_ESTRELA)       { processarEstrelaJson(nome); return; }

  if (topico == TOPICO_ATRACOES) {  // resposta com a lista de atrações
    quantidadeAtracoes = carregarLista(nome, atracaoIds, atracaoNomes, atracaoResumos);
    atracaoAtual = 0;
    Serial.println(String(quantidadeAtracoes) + " atrações carregadas do banco");
    return;
  }

  if (topico == TOPICO_OBRAS) {  // resposta com as obras da atração escolhida
    quantidadeObras = carregarLista(nome, obraIds, obraNomes, obraDescricoes);
    obraAtual = 0;
    esperandoObras = false;
    Serial.println(String(quantidadeObras) + " obras carregadas do banco");
    if (liberado && vendoObras) mostrarTelaAtual();
    return;
  }

  Serial.println("Nome: " + nome);
  nome.trim();
  if (nome == "[]") {
    mostrarNaoCadastrado();
    liberado = false;
    mostrandoResultado = true;  // volta pra espera em 5 s
    instanteResultado = millis();
  } else {
    mostrarBoasVindas(nome);
    liberado = true;            // agora o joystick funciona
    vendoObras = false;         // sempre começa pelas atrações
    instanteUltimoMovimento = millis();
  }
}

void reconectarWiFi() {
  if (WiFi.status() != WL_CONNECTED) {
    WiFi.begin(WIFI_REDE, WIFI_SENHA);
    Serial.print("Conectando ao WiFi...");
    while (WiFi.status() != WL_CONNECTED) {
      Serial.print(".");
      delay(1000);
    }
    Serial.println(" conectado!");
  }
}

// Pede a lista de atrações ao Node-RED e mostra no Serial se o envio deu certo.
// Manda "todas" em vez de "" porque alguns clientes/ferramentas ignoram mensagem vazia.
unsigned long instantePedidoAtracoes = 0;
void pedirAtracoes() {
  bool enviado = mqtt.publish(TOPICO_PEDIR_ATRACOES, "todas");
  if (enviado) Serial.println("Pedido de atrações enviado");
  else         Serial.println("Falha ao pedir atrações (erro " + String((int)mqtt.lastError()) + ")");
  instantePedidoAtracoes = millis();
}

void reconectarMQTT() {
  if (!mqtt.connected()) {
    Serial.print("Conectando MQTT...");
    while (!mqtt.connected()) {
      mqtt.connect("jvcasc", mqttLoginAtual.c_str(), mqttSenhaAtual.c_str());
      Serial.print(".");
      delay(1000);
    }
    Serial.println(" conectado!");
    mqtt.subscribe(TOPICO_PESSOA);
    mqtt.subscribe(TOPICO_ATRACOES);
    mqtt.subscribe(TOPICO_OBRAS);
    mqtt.subscribe(TOPICO_LED_ADMIN);
    mqtt.subscribe(TOPICO_LED_VISITANTE);
    mqtt.subscribe(TOPICO_ESTRELA);
    pedirAtracoes();
  }
}


// ======================= Programa =======================

void setup() {
  Serial.begin(115200);

  SPI.begin();
  rfid.PCD_Init();

  tela.init();
  tela.setRotation(3);
  fontes.begin(tela);

  joystickCima.setPressHandler(entrarNaAtracao);
  joystickBaixo.setPressHandler(apertouBaixo);
  joystickEsquerda.setPressHandler(irParaEsquerda);
  joystickDireita.setPressHandler(irParaDireita);
  joystickCentro.setPressHandler(escolherObra);

  base.setMaxSpeed(PASSOS_POR_VOLTA * RPM_BASE / 60.0);
  base.setAcceleration(ACELERACAO_BASE);
  base.disableOutputs();

  if (!ledcAttach(PINO_INCLINACAO, FREQUENCIA_SERVO, RESOLUCAO_SERVO)) {
    Serial.println("Erro ao configurar o PWM do servo no pino " + String(PINO_INCLINACAO));
  }
  moverInclinacao(90);

  reconectarWiFi();

  // Busca as configurações cadastradas no site
  buscarConfiguracoesESP();

  sincronizarRelogio();

  conexaoSegura.setCACert(certificado1);
  mqtt.begin(mqttBrokerAtual.c_str(), mqttPortaAtual, conexaoSegura);
  mqtt.onMessage(recebeuMensagem);
  mqtt.setKeepAlive(10);
  reconectarMQTT();

  FastLED.addLeds<WS2812B, PINO_DADOS, GRB>(leds, NUM_LEDS);
  FastLED.setBrightness(100);
  FastLED.clear(true);

  mostrarTelaEspera();
}

void loop() {
  if (!base.isRunning()) {
    reconectarWiFi();
    reconectarMQTT();
  }
  mqtt.loop();

  lerSerial();
  atualizarBase();

  if (alvo != "" && !base.isRunning() && millis() - ultimaConsulta >= INTERVALO_CONSULTA) {
    acompanharAlvo();
  }

  // Lista ainda vazia (Node-RED fora do ar no boot, mensagem perdida...): pede de novo a cada 5 s
  if (quantidadeAtracoes == 0 && millis() - instantePedidoAtracoes > 5000) {
    pedirAtracoes();
  }

  joystickCima.process();
  joystickBaixo.process();
  joystickEsquerda.process();
  joystickDireita.process();
  joystickCentro.process();

  // Segurou o centro do joystick por 5 s: mostra o QR code
  if (joystickCentro.isPressed()) {
    if (!segurandoCentro) {
      segurandoCentro = true;
      instanteApertouCentro = millis();
    } else if (!mostrandoQR && millis() - instanteApertouCentro >= 5000) {
      mostrarQRCode();
    }
  } else {
    segurandoCentro = false;
  }

  // QR na tela há 15 s: volta pra tela de antes
  if (mostrandoQR && millis() - instanteQR > 15000) {
    mostrandoQR = false;
    instanteUltimoMovimento = millis();  // não deixa cair no timeout de inatividade logo em seguida
    if (liberado) mostrarTelaAtual();
    else          mostrarTelaEspera();
  }

  // Passou o cartão: manda o UID pro Node-RED (a resposta cai em recebeuMensagem)
  if (rfid.PICC_IsNewCardPresent() && rfid.PICC_ReadCardSerial()) {
    String uid = lerRFID();
    Serial.println("UID: " + uid);
    mqtt.publish(TOPICO_CARTAO, uid);
    rfid.PICC_HaltA();
  }

  // Depois de 5 s mostrando o resultado, volta pra tela de espera
  if (mostrandoResultado && millis() - instanteResultado > 5000) {
    mostrarTelaEspera();
    mostrandoResultado = false;
  }

  // Ficou TEMPO_INATIVO sem mexer no joystick: bloqueia e volta pra tela de espera
  if (liberado && !mostrandoQR && millis() - instanteUltimoMovimento > TEMPO_INATIVO) {
    liberado = false;
    vendoObras = false;
    mostrarTelaEspera();
  }

  // ---- Fita de LED ----
  unsigned long tempoAtual = millis();

  if (modoAtual != MODO_IDLE && (tempoAtual - ultimaInteracao) >= TEMPO_INATIVIDADE) {
    modoAtual = MODO_IDLE;
    Serial.println("Inatividade: retornando ao modo padrao.");
  }

  if ((tempoAtual - tempoAnterior) >= VELOCIDADE) {
    tempoAnterior = tempoAtual;
    pisca = !pisca;

    if (modoAtual == MODO_IDLE) animarIdle();
    if (modoAtual == MODO_ACHAR) animarAchar();
    if (modoAtual == MODO_LOTACAO) animarLotacao();
    if (modoAtual == MODO_ROTA) animarRota();
    if (modoAtual == MODO_HISTORICO) animarHistorico();

    FastLED.show();
  }
}

/* Mensagens que a fita de LED entende:
 *
 * museu/admin (ID 0 e LED 0 ja sao fixos da Entrada)
 *    [
 *      {"id": 1, "nome": "Fosseis", "led": 14, "lotacao": 80, "cor": "amarelo"},
 *      {"id": 2, "nome": "Galaxia", "led": 90, "lotacao": 25, "cor": "roxo"}
 *    ]
 *    Cores: vermelho, laranja, amarelo, limao, verde, turquesa,
 *           ciano, celeste, azul, roxo, magenta, rosa, branco
 *
 * museu/visitante
 *    {"modo": "idle"}
 *    {"modo": "lotacao"}
 *    {"modo": "achar", "id": 1}
 *    {"modo": "rota", "origem": 0, "destino": 1}
 *    {"modo": "historico", "paradas": [0, 1, 2]}
 */
