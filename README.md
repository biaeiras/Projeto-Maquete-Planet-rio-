# Projeto Maquete Planetário 

## Sistema Interativo de Museu com IoT

### Alunos

● Bianca Eiras

● Pedro Simas

● João Victor

● Nelson


### Visão Geral

O projeto consiste no desenvolvimento de uma maquete interativa do Planetário da Gávea, integrando desenvolvimento web, banco de dados, Internet das Coisas (IoT) e sistemas embarcados.

O objetivo é permitir que os visitantes interajam com as atrações da maquete por meio de um site público e dispositivos físicos, enquanto os administradores podem cadastrar e gerenciar as atrações, obras e configurações do sistema.

A solução integra interfaces web, uma API desenvolvida em Python, banco de dados PostgreSQL, comunicação MQTT e microcontroladores ESP32.

## Tecnologias Utilizadas

● **Frontend:**
- HTML
- CSS
- JavaScript

● **Backend:**
- Python
- Flask
- API REST

● **Banco de Dados:**
- PostgreSQL

● **Comunicação:**
- MQTT
- Node-RED

● **Microcontrolador:**
- ESP32
- Programação em C++ (Arduino)

## Estrutura do Projeto

O sistema é dividido em diferentes módulos:

### 1. Site Administrativo

Desenvolvido para permitir o gerenciamento das informações do museu.

![Site Administrativo](imagens-read-me/siteAdmin.png)

Principais funcionalidades:

- Cadastro, edição e exclusão de atrações.
- Cadastro e gerenciamento das informações das atrações.
- Gerenciamento das obras associadas às atrações.
- Upload e atualização da imagem do mapa da maquete.
- Posicionamento das atrações e obras no mapa virtual.
- Definição da área de alcance (raio) de cada atração.
- Configuração dos parâmetros de comunicação dos ESP32.
- Autenticação de administradores.



### 2. Site Público

Interface destinada aos visitantes, permitindo conhecer e interagir com as atrações da maquete.

![Site Administrativo](imagens-read-me/sitePublico.png)

Principais funcionalidades:

- Visualização das atrações cadastradas.
- Exibição de informações e detalhes de cada atração.
- Visualização das obras, artistas, descrições e curiosidades.
- Pesquisa de estrelas e constelações.
- Solicitação de rotas entre atrações.
- Integração com a maquete por meio de mensagens MQTT.

### 3. API e Banco de Dados

O backend foi desenvolvido utilizando Python e Flask, responsável por intermediar a comunicação entre os sites e o banco de dados.

O PostgreSQL armazena informações como:

- Atrações.
- Usuários administradores.
- Configurações dos ESP32.
- Coordenadas das atrações e obras.
- Registros de acesso às atrações.

A API disponibiliza rotas para cadastro, consulta, edição e exclusão de informações, além de realizar a comunicação com os demais módulos do sistema.

### 4. Sistema Embarcado — ESP32

O sistema embarcado é responsável pela interação física com a maquete.

Componentes e funcionalidades:

- **RFID:** identificação dos visitantes por meio de cartões.
- **Display E-paper:** exibição de mensagens de boas-vindas, atrações e informações das obras.
- **Joystick:** navegação entre atrações e obras.
- **Fita de LED RGB:** representação visual das atrações e das rotas na maquete.
- **MQTT:** recebimento e envio de mensagens para integração com o sistema.


## Funcionamento Geral

O funcionamento do sistema ocorre por meio da integração dos módulos:

1. O administrador cadastra as atrações e suas informações no site administrativo.
2. Os dados são armazenados no banco PostgreSQL por meio da API Flask.
3. O site público consulta a API para apresentar as atrações e suas obras aos visitantes.
4. As interações realizadas no site podem gerar mensagens MQTT.
6. O ESP32 recebe as informações e executa as ações correspondentes na maquete, utilizando o display E-paper, o RFID, o joystick e a fita de LED.

## Desenvolvimento e Integração

O projeto foi desenvolvido em módulos, permitindo que as diferentes partes fossem implementadas e testadas separadamente.

Durante o desenvolvimento, foram realizadas integrações entre:

- Sites administrativos e públicos.
- API Flask e banco de dados PostgreSQL.
- Backend e broker MQTT.
- Node-RED e dispositivos ESP32.
- Componentes eletrônicos e elementos físicos da maquete.

A proposta é reunir todas essas funcionalidades em um único sistema interativo, proporcionando uma experiência de visitação integrada entre o ambiente digital e a maquete física.


## Configuração do ambiente

Antes de executar o projeto, é necessário criar um ambiente virtual Python dentro da pasta `back`.

### 1. Acesse a pasta do backend

```bash
cd back
```

### 2. Crie o ambiente virtual

```bash
python -m venv venv
```

### 3. Ative o ambiente virtual

**Windows (CMD):**
```bash
venv\Scripts\activate
```

**Windows (PowerShell):**
```powershell
.\venv\Scripts\Activate.ps1
```

### 4. Instale as dependências

```bash
pip install flask psycopg[binary] python-dotenv flask-cors cryptography paho-mqtt
```

### 5. Configure o arquivo `.env`

## Configuração do arquivo .env

O projeto utiliza variáveis de ambiente para armazenar informações de conexão com o banco de dados, broker MQTT e chaves de segurança.

Após criar o ambiente virtual, crie um arquivo chamado `.env` dentro da pasta `back`.

O arquivo deve seguir este formato:

```env
# Configurações do banco de dados PostgreSQL
DB_HOST=localhost
DB_PORT=5432
DB_NAME=nome_do_banco
DB_USER=usuario_do_banco
DB_PASSWORD=sua_senha

# Chaves de segurança da aplicação
SECRET_KEY=gere_uma_chave_secreta
FERNET_KEY=gere_uma_chave_fernet

# Configurações da API do ESP32
ESP32_API_KEY=gere_uma_chave_de_acesso

# Configurações do broker MQTT
MQTT_BROKER=endereco_do_broker
MQTT_PORT=8883
MQTT_USER=usuario_mqtt
MQTT_PASSWORD=sua_senha_mqtt
```

**Importante:**
- Substitua os valores de exemplo pelos dados do seu ambiente.
- Não utilize aspas nos valores, a menos que necessário.
- Não compartilhe o arquivo `.env` nem o envie ao GitHub.
- O arquivo `.env` deve permanecer dentro da pasta `back`.


### 6. Execute o backend

```bash
python app.py
```

## Dashboard Grafana

O projeto utiliza o Grafana para visualizar e acompanhar os dados registrados durante a utilização da maquete do planetário.

O dashboard apresenta indicadores como:

- Total de escolhas realizadas pelos visitantes.
- Atrações mais escolhidas.
- Histórico de escolhas por dia.
- Total de atrações diferentes escolhidas.
- Horários de pico de utilização.
- Total de rotas solicitadas.
- Total de pesquisas de planetas e constelações.
- Atrações mais escolhidas como origem e destino.

![Dashboard Grafana](grafana/imagem-grafana/dashboard.png)

### Arquivos do Grafana

Na pasta `grafana/` estão disponíveis:

- `dashboard-museu.json`: arquivo exportado para importação do dashboard no Grafana.
- `imagens-grafana/`: imagens demonstrativas dos painéis e indicadores.
