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

CREATE TABLE acessos_atracoes_site_publico (
    id INTEGER GENERATED ALWAYS AS IDENTITY PRIMARY KEY,
    atracao_id INTEGER NOT NULL REFERENCES atracoes(id),
    data_acesso TIMESTAMP DEFAULT CURRENT_TIMESTAMP
);

---grafana

SELECT
    a.nome AS atracao,
    COUNT(*) AS total_escolhas
FROM acessos_atracoes_site_publico ac
JOIN atracoes a
    ON a.id = ac.atracao_id
GROUP BY a.nome
ORDER BY total_escolhas DESC;

SELECT
    COUNT(*) AS total_escolhas
FROM acessos_atracoes_site_publico

SELECT
    date_trunc('day', data_acesso) AS time,
    COUNT(*) AS escolhas
FROM acessos_atracoes_site_publico
GROUP BY 1
ORDER BY 1;


SELECT
    COUNT(DISTINCT atracao_id) AS atracoes_escolhidas
FROM acessos_atracoes_site_publico;