import os
import json
import time
import paho.mqtt.client as mqtt
from dotenv import load_dotenv
from pathlib import Path

load_dotenv()

# Configurações MQTT
MQTT_BROKER = os.getenv("MQTT_BROKER")
MQTT_PORTA = int(os.getenv("MQTT_PORT", 8883))
MQTT_LOGIN = os.getenv("MQTT_USER")
MQTT_SENHA = os.getenv("MQTT_PASSWORD")

TOPICO_VISITANTE = "museu/visitante"

CERTIFICADO = Path(__file__).parent / "certificado.pem"

cliente = mqtt.Client( mqtt.CallbackAPIVersion.VERSION2,client_id="site_museu")

cliente.username_pw_set(MQTT_LOGIN, MQTT_SENHA)
cliente.tls_set(ca_certs=str(CERTIFICADO))


# Recebe mensagens do broker
def recebeuMensagem(cliente, dados, mensagem):
    print("Mensagem recebida:", mensagem.topic)
    print(mensagem.payload.decode())


# Reconecta ao MQTT
def reconectarMQTT():
    try:
        if not cliente.is_connected():
            print("Conectando MQTT...")
            cliente.connect(MQTT_BROKER, MQTT_PORTA, 60)
            cliente.loop_start()

    except Exception as erro:
        print("Erro ao conectar MQTT:", erro)
        time.sleep(2)

# Publica a rota escolhida
def publicarRota(origem, destino):
    mensagem = {
        "modo": "rota",
        "origem": int(origem),
        "destino": int(destino)
    }

    resultado = cliente.publish(TOPICO_VISITANTE, json.dumps(mensagem), qos=1)

    resultado.wait_for_publish(timeout=5)

    return resultado.is_published()

def publicarAtracoes(atracoes):
    mensagem = []

    for atracao in atracoes:
        mensagem.append({
            "id": atracao["id"],
            "nome": atracao["nome"],
            "led":  atracao["led"],
            "lotacao": None,
            "cor": atracao["cor"]
        })

    print("Conectado ao MQTT?", cliente.is_connected())
    print("Enviando para museu/admin:", json.dumps(mensagem))

    resultado = cliente.publish("museu/admin", json.dumps(mensagem), qos=1)

    print("Código da publicação:", resultado.rc)

    resultado.wait_for_publish(timeout=5)

    print("Publicação concluída?", resultado.is_published())

    return resultado.is_published()


def publicarCoordenadas(atracao):
    mensagem = {
        "id": atracao["id"],
        "nome": atracao["nome"],
        "coordenada_x": atracao["coordenada_x"],
        "coordenada_y": atracao["coordenada_y"]
    }

    resultado = cliente.publish(
        "museu/coordenadas",
        json.dumps(mensagem),
        qos=1
    )

    resultado.wait_for_publish(timeout=5)

    return resultado.is_published()

# Publica a estrela escolhida pelo visitante
def publicarEstrela(estrela):
    mensagem = {
        "modo": "estrela",
        "estrela": estrela
    }

    resultado = cliente.publish(
        "museu/estrela",
        json.dumps(mensagem),
        qos=1
    )

    resultado.wait_for_publish(timeout=5)

    return resultado.is_published()

cliente.on_message = recebeuMensagem

# Quando conectar ao broker
def conectado(cliente, dados, flags, motivo, propriedades):
    if motivo == 0:
        print("MQTT conectado com sucesso!")
    else:
        print("Falha na conexão:", motivo)


cliente.on_connect = conectado

def iniciarMQTT():
    reconectarMQTT()