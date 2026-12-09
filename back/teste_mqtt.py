from mqtt import iniciarMQTT, publicarRota
import time

iniciarMQTT()

print("Aguardando conexão...")

time.sleep(2)

resultado = publicarRota(2, 5)

if resultado:
    print("Rota enviada com sucesso!")
else:
    print("Erro ao enviar rota.")