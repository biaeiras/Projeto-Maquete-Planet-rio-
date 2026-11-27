-- Cria a tabela de atrações do museu
CREATE TABLE IF NOT EXISTS atracoes (
    id INTEGER GENERATED ALWAYS AS IDENTITY PRIMARY KEY,
    nome VARCHAR(100) NOT NULL,
    resumo TEXT,
    link TEXT,
    qtd_obras INTEGER DEFAULT 7,
    coordenada_x DECIMAL(5,2),
    coordenada_y DECIMAL(5,2)
);

CREATE TABLE usuarios_site_atracoes (
    id INTEGER GENERATED ALWAYS AS IDENTITY PRIMARY KEY,
    nome VARCHAR(100) NOT NULL,
    email VARCHAR(150) NOT NULL UNIQUE,
    senha VARCHAR(255) NOT NULL,
    tipo VARCHAR(30) NOT NULL DEFAULT 'administrador'
);

ALTER TABLE atracoes
ADD COLUMN link_imagem TEXT;

UPDATE atracoes
SET link_imagem = 'https://www.fcvbrj.org.br/Midia/Fotos/Imagem-da-Nebulosa-da-Helice-projetada-no-Planetario-Supernova-da-ESO(0001).png'
WHERE id = 1;

CREATE TABLE configuracoes_esp (
    id INTEGER GENERATED ALWAYS AS IDENTITY PRIMARY KEY,
    ip VARCHAR(45) NOT NULL,
    nome VARCHAR(100) NOT NULL,
    ssid VARCHAR(100) NOT NULL,
    senha_wifi TEXT NOT NULL,
    atualizado_em TIMESTAMP DEFAULT CURRENT_TIMESTAMP
);