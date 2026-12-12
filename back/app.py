from flask import Flask, request, jsonify, session, send_from_directory, redirect
import psycopg 
from flask import render_template
import os
from dotenv import load_dotenv
from flask_cors import CORS
from werkzeug.security import generate_password_hash
from werkzeug.security import check_password_hash
from werkzeug.utils import secure_filename
from flask import render_template_string

from pathlib import Path

from cryptography.fernet import Fernet
from mqtt import iniciarMQTT, publicarRota, publicarAtracoes, publicarCoordenadas, publicarEstrela

load_dotenv()

#codificar senha do esp32
chave = os.getenv("FERNET_KEY")
fernet = Fernet(chave.encode())
ESP32_API_KEY = os.getenv("ESP32_API_KEY")

app = Flask(__name__)

CAMINHO_FRONT = Path(__file__).parent.parent / "front"

CAMINHO_ADMIN = CAMINHO_FRONT / "admin"

CAMINHO_PUBLICO = CAMINHO_FRONT / "publico"

#verifica se o cookie da sessão é legítimo 
#o cookie guarda os dados da sessão 
app.secret_key = os.getenv("SECRET_KEY") 
CORS(app)

def conectar_banco():
    return psycopg.connect(
        host=os.getenv("DB_HOST"),
        port=os.getenv("DB_PORT"),
        dbname=os.getenv("DB_NAME"),
        user=os.getenv("DB_USER"),
        password=os.getenv("DB_PASSWORD")

    )
def testar_conexao(): 
    try: 
        conexao = conectar_banco()
        print("Conexão com PostgreSQL realizada com sucesso!")

        conexao.close()

    except Exception as erro: 
        print("Erro ao conectar com PostgreSQL: ")
        print(erro)


@app.route("/") 
def inicio(): 
    return "API do Museu funcionando!"


@app.route("/atracoes", methods = ["POST"])
def cadastrar_atracao(): 

    if "usuario_id" not in session:
        return jsonify({
            "mensagem": "Faça login para continuar."
    }), 401


    dados = request.get_json()

    nome = dados["nome"]
    coordenada_x = dados["coordenada_x"]
    coordenada_y = dados["coordenada_y"]
    raio = dados["raio"]

    led = dados.get("led")

    if led is None or not str(led).isdigit() or not 1 <= int(led) <= 98:
        return jsonify({"mensagem": "Selecione um LED entre 1 e 98."}), 400

    led = int(led)

    cor = dados.get("cor")

    cores_permitidas = [
        "vermelho", "verde", "azul", "amarelo",
        "laranja", "roxo", "ciano", "magenta"
    ]

    if cor not in cores_permitidas:
        return jsonify({"mensagem": "Selecione uma cor válida."}), 400



    try: 
        conexao = conectar_banco()

        cursor = conexao.cursor()

        cursor.execute("SELECT id FROM atracoes WHERE LOWER(nome) = LOWER(%s)", (nome,))

        if cursor.fetchone():
            return jsonify({
                "mensagem": "Já existe uma atração cadastrada com esse nome."
            }), 400

        cursor.execute("""
            SELECT id FROM atracoes
            WHERE led = %s
        """, (led,))
        
        if cursor.fetchone():
            cursor.close()
            conexao.close()
            return jsonify({
                "mensagem": "Esse LED já está sendo usado por outra atração."
            }), 400
            
        cursor.execute("""
            INSERT INTO atracoes (nome, coordenada_x, coordenada_y, raio, led, cor)
            VALUES (%s, %s, %s, %s, %s, %s)
            RETURNING id;
        """, (nome, coordenada_x, coordenada_y, raio, led, cor))

    
        id_atracao = cursor.fetchone()[0]

        conexao.commit()

        cursor.close()
        conexao.close()

        print("TESTE: chamando atualização MQTT")

        atualizar_atracoes_mqtt()
        enviar_coordenada_mqtt(id_atracao)

        return jsonify({
            "id": id_atracao,
            "nome": nome,
            "led": led,
            "coordenada_x": coordenada_x,
            "coordenada_y": coordenada_y,
            "mensagem": "Atração cadastrada com sucesso!"
        }), 201

    except Exception as erro:
        print("Erro ao cadastrar atração:", erro)

        return jsonify({
            "mensagem": "Erro ao cadastrar atração."
        }), 500


@app.route("/obras", methods=["GET"])
def listar_obras():
    try:
        conexao = conectar_banco()
        cursor = conexao.cursor()

        cursor.execute("""
            SELECT id, titulo, artista, ano, imagem_url, descricao, atracao,
                   coordenada_x, coordenada_y
            FROM obra
            ORDER BY id;
        """)

        obras = cursor.fetchall()

        cursor.close()
        conexao.close()

        lista_obras = []

        for obra in obras:
            lista_obras.append({
                "id": obra[0],
                "titulo": obra[1],
                "artista": obra[2],
                "ano": obra[3],
                "imagem_url": obra[4],
                "descricao": obra[5],
                "atracao": obra[6],
                "coordenada_x": obra[7],
                "coordenada_y": obra[8]
            })

        return jsonify(lista_obras), 200

    except Exception as erro:
        print("Erro ao listar obras:", erro)
        return jsonify({"mensagem": "Erro ao listar obras."}), 500


    
@app.route("/atracoes", methods = ["GET"])
def listar_atracoes():
    try: 
        conexao = conectar_banco()
        
        cursor = conexao.cursor()

        cursor.execute("""
            SELECT id, nome, resumo, link, qtd_obras,
                coordenada_x, coordenada_y, link_imagem, raio, led, cor
            FROM atracoes
            ORDER BY id;
        """)

        atracoes = cursor.fetchall()

        cursor.close()

        conexao.close()

        listar_atracoes = []

        for atracao in atracoes: 
            listar_atracoes.append({
                "id": atracao[0], 
                "nome": atracao[1], 
                "resumo": atracao[2], 
                "link" : atracao[3], 
                "qtd_obras": atracao[4],
                "coordenada_x": float(atracao[5]) if atracao[5] is not None else None,
                "coordenada_y": float(atracao[6]) if atracao[6] is not None else None, 
                "link_imagem": atracao[7], 
                "raio": float(atracao[8]) if atracao[8] is not None else None, 
                "led": atracao[9], 
                "cor": atracao[10]
            })

        return jsonify(listar_atracoes), 200

    except Exception as erro: 
        print("Erro ao listar atrações", erro)

        return jsonify({"mensagem": "Erro ao cadastrar atração." }), 500
            
@app.route("/atracoes/<int:id>", methods=["DELETE"])
def excluir_atracao(id):

    if "usuario_id" not in session:
            return jsonify({
                "mensagem": "Faça login para continuar."
    }), 401

    try:
        conexao = conectar_banco()
        cursor = conexao.cursor()

        cursor.execute("""
            DELETE FROM atracoes
            WHERE id = %s
            RETURNING id;
        """, (id,))

        atracao_excluida = cursor.fetchone()

        conexao.commit()

        cursor.close()
        conexao.close()

        if atracao_excluida is None:
            return jsonify({
                "mensagem": "Atração não encontrada."
            }), 404

        return jsonify({
            "mensagem": "Atração excluída com sucesso!"
        }), 200

    except Exception as erro:
        print("Erro ao excluir atração:", erro)

        return jsonify({
            "mensagem": "Erro ao excluir atração."
        }), 500


@app.route("/atracoes/<int:id>", methods =["PUT"])

def editar_atracao(id): 

    if "usuario_id" not in session:
            return jsonify({
                "mensagem": "Faça login para continuar."
    }), 401

    dados = request.get_json()
    nome = dados["nome"]
    coordenada_x = dados["coordenada_x"]
    coordenada_y = dados["coordenada_y"]
    raio = dados["raio"]
    led = dados.get("led")

    if led is None or not str(led).isdigit() or not 1 <= int(led) <= 98:
        return jsonify({"mensagem": "Selecione um LED entre 1 e 98."}), 400

    led = int(led)


    cor = dados.get("cor")

    cores_permitidas = [
        "vermelho", "verde", "azul", "amarelo",
        "laranja", "roxo", "ciano", "magenta"
    ]

    if cor not in cores_permitidas:
        return jsonify({"mensagem": "Selecione uma cor válida."}), 400

    try: 
        conexao = conectar_banco()
        cursor = conexao.cursor()

        cursor.execute("""
            SELECT id FROM atracoes
            WHERE led = %s AND id <> %s
        """, (led, id))

        if cursor.fetchone():
            cursor.close()
            conexao.close()
            return jsonify({
                "mensagem": "Esse LED já está sendo usado por outra atração."
            }), 400


        cursor.execute("""
            UPDATE atracoes
            SET nome = %s,
                coordenada_x = %s,
                coordenada_y = %s,
                raio = %s,
                led = %s, 
                cor = %s
            WHERE id = %s
            RETURNING id;
        """, (nome, coordenada_x, coordenada_y, raio, led, cor, id))
        atracao_atualizada = cursor.fetchone()

        conexao.commit()

        cursor.close()
        conexao.close()

        atualizar_atracoes_mqtt()
        enviar_coordenada_mqtt(id)

        if atracao_atualizada is None:
            return jsonify({"mensagem": "Atração não encontrada."}), 404

        return jsonify({
            "id": id,
            "nome": nome,
            "led": led,
            "coordenada_x": coordenada_x,
            "coordenada_y": coordenada_y,
            "mensagem": "Atração atualizada com sucesso!"
        }), 200

    except Exception as erro:
        print("Erro ao editar atração:", erro)

        return jsonify({"mensagem": "Erro ao atualizar atração."}), 500

def criar_usuário_admin(): 
    conexao = conectar_banco(); 
    cursor = conexao.cursor(); 

    nome = "Admin"
    email = "admin@museu.com"
    senha = "Museu123"

    senha_hash = generate_password_hash(senha); 


    cursor.execute("""
        INSERT INTO usuarios_site_atracoes (nome, email, senha)
        VALUES (%s, %s, %s)
        ON CONFLICT (email) DO NOTHING;
    """, (nome, email, senha_hash))

    conexao.commit()
    cursor.close()
    conexao.close()

    print("Usuário administrador criado ou já existente!")


"""ROTAS para os sites """

@app.route("/publico")
def pagina_publica():
    return send_from_directory(CAMINHO_PUBLICO, "sitePublicoAtracoes.html")

@app.route("/publico/<path:arquivo>")
def arquivos_publicos(arquivo):
    return send_from_directory(CAMINHO_PUBLICO, arquivo)

@app.route("/admin/login")
def pagina_login(): 
    return send_from_directory(CAMINHO_ADMIN, "siteLogin.html")


@app.route("/admin/cadastro")
def pagina_cadastro(): 

    if "usuario_id" not in session:
        return redirect("/admin/login")

    return send_from_directory(CAMINHO_ADMIN, "siteCadastro.html")

@app.route("/admin/<path:arquivo>")
def arquivos_admin(arquivo):
    return send_from_directory(CAMINHO_ADMIN, arquivo)

@app.route("/logout")
def logout():
    session.clear();
    return redirect("/admin/login")


@app.route("/login", methods = ["POST"])
def login():

    dados = request.get_json()

    email = dados.get("email")
    senha = dados.get("senha")


    try: 
        conexao = conectar_banco()

        #o cursor permite enviar comandos pela a conexão com o banco 
        
        cursor = conexao.cursor()

        cursor.execute("""
            SELECT id, nome, email, senha
            FROM usuarios_site_atracoes
            WHERE email = %s;
        """, (email,))

        usuario = cursor.fetchone()

        cursor.close()

        conexao.close()

        if usuario is None: 
            return jsonify({"mensagem": "Email ou senha incorretos"}), 401


        senha_hash = usuario[3]; 

        if not check_password_hash(senha_hash, senha): 
            #401 - autenticação inválida 
            return jsonify({"mensagem": "Email ou senha incorreta"}), 401

        #guardando na sessão quem está conectado para não acessar diretamente outras telas sem passar pelo login

        session["usuario_id"] = usuario[0]; 
        session["usuario_nome"] = usuario[1]; 


        return jsonify({
            "mensagem": "Login realizado com sucesso!",
            "usuario": {
                "id": usuario[0],
                "nome": usuario[1],
                "email": usuario[2]
            }
        }), 200


    except Exception as erro: 
        print("Erro ao realizar login", erro)

        return jsonify({ "mensagem": "Erro ao realizar login"}), 500


@app.route("/mapa", methods=["POST"])
def salvar_mapa():
    if "usuario_id" not in session:
        return jsonify({"mensagem": "Faça login para continuar."}), 401

    arquivo = request.files.get("imagem")

    if not arquivo or arquivo.filename == "":
        return jsonify({"mensagem": "Nenhuma imagem foi selecionada."}), 400

    extensao = arquivo.filename.rsplit(".", 1)[-1].lower()

    extensoes_permitidas = { "jpg", "jpeg"}

    if extensao not in extensoes_permitidas:
        return jsonify({"mensagem": "Formato de imagem não permitido."}), 400

    nome_arquivo = secure_filename(f"mapa_atual.{extensao}")

    pasta_imagens = CAMINHO_ADMIN / "img"
    pasta_imagens.mkdir(parents=True, exist_ok=True)

    arquivo.save(pasta_imagens / nome_arquivo)

    caminho_configuracao = Path(__file__).parent / "mapa_atual.txt"
    caminho_configuracao.write_text(nome_arquivo, encoding="utf-8")

    return jsonify({"mensagem": "Mapa salvo com sucesso!"}), 200


@app.route("/mapa-atual", methods=["GET"])
def obter_mapa_atual():
    caminho_configuracao = Path(__file__).parent / "mapa_atual.txt"

    if caminho_configuracao.exists():
        nome_arquivo = caminho_configuracao.read_text(encoding="utf-8").strip()
    else:
        nome_arquivo = "maquete.avif"

    return send_from_directory(CAMINHO_ADMIN / "img", nome_arquivo)



@app.route("/configurar-esp", methods=["POST"])
def configurar_esp():

    if "usuario_id" not in session:
        return redirect("/admin/login")

    nome = request.form.get("nome")
    ssid = request.form.get("ssid")
    senha = request.form.get("senha")
    mqtt_broker = request.form.get("mqtt_broker")
    mqtt_porta = request.form.get("mqtt_porta")
    mqtt_usuario = request.form.get("mqtt_usuario")
    mqtt_senha = request.form.get("mqtt_senha")

    if not all([nome, ssid, senha, mqtt_broker, mqtt_porta, mqtt_usuario, mqtt_senha ]):
        return "Preencha todos os campos!", 400

    senha_criptografada = fernet.encrypt( senha.encode()).decode()
    mqtt_senha_criptografada = fernet.encrypt(mqtt_senha.encode()).decode()

    conexao = conectar_banco()
    cursor = conexao.cursor()

    cursor.execute("""
    INSERT INTO site_configuracoes_esp_atracoes
    (ip, nome, ssid, senha_wifi, mqtt_broker, mqtt_porta,
     mqtt_usuario, mqtt_senha)
    VALUES (%s, %s, %s, %s, %s, %s, %s, %s)
    """, (
        "0.0.0.0",
        nome,
        ssid,
        senha_criptografada,
        mqtt_broker,
        mqtt_porta,
        mqtt_usuario,
        mqtt_senha_criptografada
    ))
    conexao.commit()
    cursor.close()
    conexao.close()

    return redirect("/admin/configurar-esp")



@app.route("/admin/configurar-esp")
def pagina_configurar_esp():

    if "usuario_id" not in session:
        return redirect("/admin/login")

    conexao = conectar_banco()
    cursor = conexao.cursor()

    cursor.execute("""
        SELECT id, ip, nome, ssid
        FROM site_configuracoes_esp_atracoes
        ORDER BY id DESC
    """)

    configuracoes = cursor.fetchall()

    cursor.close()
    conexao.close()

    return render_template_string(open(CAMINHO_ADMIN / "siteConfiguracaoESP.html", encoding="utf-8").read(), configuracoes=configuracoes)


@app.route("/editar-esp/<int:id>", methods=["POST"])
def editar_esp(id):

    if "usuario_id" not in session:
        return redirect("/admin/login")

    nome = request.form.get("nome")
    ip = request.form.get("ip")
    ssid = request.form.get("ssid")
    senha = request.form.get("senha")

    if not all([nome, ip, ssid]):
        return "Preencha nome, IP e Wi-Fi!", 400

    conexao = conectar_banco()
    cursor = conexao.cursor()

    if senha:
        senha_criptografada = fernet.encrypt(senha.encode()).decode()

        cursor.execute("""
            UPDATE site_configuracoes_esp_atracoes
            SET nome = %s, ip = %s, ssid = %s, senha_wifi = %s,
                atualizado_em = CURRENT_TIMESTAMP
            WHERE id = %s
        """, (nome, ip, ssid, senha_criptografada, id))

    else:
        cursor.execute("""
            UPDATE site_configuracoes_esp_atracoes
            SET nome = %s, ip = %s, ssid = %s,
                atualizado_em = CURRENT_TIMESTAMP
            WHERE id = %s
        """, (nome, ip, ssid, id))

    conexao.commit()
    cursor.close()
    conexao.close()

    return redirect("/admin/configurar-esp")


@app.route("/excluir-esp/<int:id>", methods=["POST"])
def excluir_esp(id):

    if "usuario_id" not in session:
        return redirect("/admin/login")

    conexao = conectar_banco()
    cursor = conexao.cursor()

    cursor.execute("""
        DELETE FROM site_configuracoes_esp_atracoes
        WHERE id = %s
    """, (id,))

    conexao.commit()
    cursor.close()
    conexao.close()

    return redirect("/admin/configurar-esp")


@app.route("/registrar-acesso", methods=["POST"])
def registrar_acesso():

    dados = request.get_json()
    atracao_id = dados.get("atracao_id")

    if not atracao_id:
        return jsonify({"mensagem": "Atração não informada."}), 400

    try:
        conexao = conectar_banco()
        cursor = conexao.cursor()

        cursor.execute("""
            INSERT INTO acessos_atracoes_site_publico (atracao_id)
            VALUES (%s)
        """, (atracao_id,))

        conexao.commit()
        cursor.close()
        conexao.close()

        return jsonify({"mensagem": "Acesso registrado com sucesso!"
        }), 201

    except Exception as erro:
        print("Erro ao registrar acesso:", erro)
        return jsonify({
            "mensagem": "Erro ao registrar acesso."
        }), 500



@app.route("/enviar-rota", methods=["POST"])
def enviar_rota():
    dados = request.get_json()

    if not dados or "origem" not in dados or "destino" not in dados:
        return jsonify({"erro": "Origem e destino são obrigatórios"}), 400

    try:
        origem = int(dados["origem"])
        destino = int(dados["destino"])

        if origem == destino:
            return jsonify({"erro": "Origem e destino devem ser diferentes"}), 400

        conexao = conectar_banco()
        cursor = conexao.cursor()

        origem_banco = None if origem == 0 else origem

        cursor.execute("""
            INSERT INTO acessos_atracoes_site_publico
            (origem, destino)
            VALUES (%s, %s)
        """, (origem_banco, destino))

        conexao.commit()
        cursor.close()
        conexao.close()

        resultado = publicarRota(origem, destino)

        if resultado:
            return jsonify({"mensagem": "Rota enviada com sucesso!"})

        return jsonify({"erro": "Não foi possível enviar a rota"}), 502

    except (ValueError, TypeError):
        return jsonify({"erro": "IDs inválidos"}), 400

def atualizar_atracoes_mqtt():
    try:
        conexao = conectar_banco()
        cursor = conexao.cursor()

        cursor.execute("""
           SELECT id, nome, led, cor FROM atracoes ORDER BY id
        """)

        resultados = cursor.fetchall()

        atracoes = [
            {
                "id": linha[0],
                "nome": linha[1],
                "led": linha[2],
                "cor": linha[3]
            }
            for linha in resultados
        ]

        cursor.close()
        conexao.close()

        if not publicarAtracoes(atracoes):
            print("Não foi possível enviar as atrações para o MQTT.")

    except Exception as erro:
        print("Erro ao atualizar atrações no MQTT:", erro)


def enviar_coordenada_mqtt(id_atracao):
    try:
        conexao = conectar_banco()
        cursor = conexao.cursor()

        cursor.execute("""
            SELECT id, nome, coordenada_x, coordenada_y, led, cor
            FROM atracoes
            WHERE id = %s
        """, (id_atracao,))
        resultado = cursor.fetchone()

        cursor.close()
        conexao.close()

        if resultado is None:
            return

        atracao = {
            "id": resultado[0],
            "nome": resultado[1],
            "coordenada_x": float(resultado[2]) if resultado[2] is not None else None,
            "coordenada_y": float(resultado[3]) if resultado[3] is not None else None, 
            "led": resultado[4], 
            "cor": resultado[5]
        }

        if not publicarCoordenadas(atracao):
            print("Não foi possível enviar as coordenadas para o MQTT.")

    except Exception as erro:
        print("Erro ao enviar coordenadas para o MQTT:", erro)


@app.route("/enviar-estrela", methods=["POST"])
def enviar_estrela():
    dados = request.get_json()

    estrela = dados.get("estrela", "").strip()

    if not estrela:
        return jsonify({"erro": "Selecione um planeta ou constelacao"}), 400

    conexao = None
    cursor = None

    try:
        conexao = conectar_banco()
        cursor = conexao.cursor()

        cursor.execute("""
            INSERT INTO acessos_atracoes_site_publico (constelacao)
            VALUES (%s)
        """, (estrela,))

        conexao.commit()

        sucesso = publicarEstrela(estrela)

        if sucesso:
            return jsonify({
                "mensagem": "Estrela enviada com sucesso!"
            }), 200

        return jsonify({
            "erro": "Estrela salva no banco, mas nao foi enviada pelo MQTT."
        }), 502

    except Exception as erro:
        if conexao:
            conexao.rollback()

        print("Erro ao enviar estrela:", erro)

        return jsonify({
            "erro": "Erro ao salvar a estrela no banco."
        }), 500

    finally:
        if cursor:
            cursor.close()
        if conexao:
            conexao.close()


@app.route("/salvar-coordenadas-obras", methods=["POST"])
def salvar_coordenadas_obras():

    if "usuario_id" not in session:
        return jsonify({ "mensagem": "Faça login para continuar." }), 401

    dados = request.get_json()

    if not dados or "obras" not in dados:
        return jsonify({ "mensagem": "Nenhuma coordenada foi enviada." }), 400

    obras = dados["obras"]

    if not obras:
        return jsonify({ "mensagem": "Posicione pelo menos uma obra no mapa."}), 400

    try:
        conexao = conectar_banco()
        cursor = conexao.cursor()

        for obra in obras:
            cursor.execute("""
                UPDATE obra
                SET coordenada_x = %s,
                    coordenada_y = %s
                WHERE id = %s
            """, (
                obra["x"],
                obra["y"],
                obra["id"]
            ))

        conexao.commit()

        cursor.close()
        conexao.close()

        return jsonify({ "mensagem": "Coordenadas das obras salvas com sucesso!" }), 200

    except Exception as erro:
        print("Erro ao salvar coordenadas das obras:", erro)

        conexao.rollback()
        cursor.close()
        conexao.close()

        return jsonify({
            "mensagem": "Erro ao salvar coordenadas das obras."
        }), 500

@app.route("/api/configuracoes-esp", methods=["GET"])
def obter_configuracoes_esp():

    chave_recebida = request.headers.get("X-API-Key")

    if chave_recebida != ESP32_API_KEY:
        return jsonify({"erro": "Acesso não autorizado."}), 401
    
    try:
        conexao = conectar_banco()
        cursor = conexao.cursor()

        cursor.execute("""
            SELECT nome, ssid, senha_wifi, mqtt_broker,
                   mqtt_porta, mqtt_usuario, mqtt_senha
            FROM site_configuracoes_esp_atracoes
            ORDER BY id DESC
            LIMIT 1
        """)

        configuracao = cursor.fetchone()

        cursor.close()
        conexao.close()

        if not configuracao:
            return jsonify({"erro": "Nenhuma configuração encontrada."}), 404

        return jsonify({
            "nome": configuracao[0],
            "ssid": configuracao[1],
            "senha_wifi": fernet.decrypt(configuracao[2].encode()).decode(),
            "mqtt_broker": configuracao[3],
            "mqtt_porta": configuracao[4],
            "mqtt_usuario": configuracao[5],
            "mqtt_senha": fernet.decrypt(configuracao[6].encode()).decode()
        })

    except Exception as erro:
        print("Erro ao buscar configurações do ESP:", erro)
        return jsonify({"erro": "Não foi possível buscar as configurações."}), 500


if __name__ == "__main__": 
    testar_conexao()
    iniciarMQTT()
    criar_usuário_admin()
    app.run(host="0.0.0.0", port=5000,debug = True, use_reloader=False)


