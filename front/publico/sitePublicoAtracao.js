const containerAtracoes = document.getElementById("atracoes-container");
const templateCard = document.getElementById("template-card");

const modalDetalhes = document.getElementById("modal-detalhes");
const botaoFecharDetalhes = document.getElementById("fechar-detalhes");

const tituloEtapa = document.getElementById("titulo-etapa");
const secaoAtracoes = document.getElementById("secao-atracoes");
const secaoEstrela = document.getElementById("secao-estrela");
const entradaFixa = document.getElementById("entrada-fixa");
const subtituloAtracoes = document.getElementById("subtitulo-atracoes");
const resumoRota = document.getElementById("resumo-rota");
const origemNome = document.getElementById("origem-nome");
const rotaResumo = document.getElementById("rota-resumo");

let etapa = 1;  //etapa 1 = origem , 2 = destino, 3 = estrela
let origem = null; // tipo = "entrada" ou "atracao", id, nome} 
let destino = null; // {id, nome}

// Pesquisa de estrela
const campoEstrela = document.getElementById("campo-estrela");
const botaoEstrela = document.getElementById("botao-pesquisar-estrela");
const mensagemEstrela = document.getElementById("mensagem-estrela");

botaoEstrela.addEventListener("click", async () => {
    const estrelaDigitada = campoEstrela.value.trim();

    if (estrelaDigitada === "") {
        mensagemEstrela.textContent = "Digite o nome ou código de uma constelação.";
        return;
    }

    try {
        const resposta = await fetch("/enviar-estrela", {
            method: "POST",
            headers: {
                "Content-Type": "application/json"
            },
            body: JSON.stringify({
                estrela: estrelaDigitada
            })
        });

        const resultado = await resposta.json();

        if (!resposta.ok) {
            throw new Error(resultado.erro);
        }

        mensagemEstrela.textContent = "Pesquisa enviada com sucesso!";

    } catch (erro) {
        console.error("Erro ao enviar estrela:", erro);
        mensagemEstrela.textContent = "Não foi possível enviar a pesquisa.";
    }
});

botaoFecharDetalhes.addEventListener("click", () => {
    modalDetalhes.hidden = true;
});


document.getElementById("botao-entrada").addEventListener("click", () => {
    origem = { tipo :  "entrada", id: null, nome: "Entrada do museu" };
    etapa = 2; 
    atualizarTela(); 
});

document.getElementById("alterar-origem").addEventListener("click", () => {
    origem = null; 
    destino = null; 
    etapa = 1; 
    atualizarTela(); 
});


//Buscando no banco as atracoes 
async function carregarAtracoes(){

    try {
        const resposta = await fetch("/atracoes");

        const atracoes = await resposta.json(); 

        containerAtracoes.innerHTML = ""; 

        atracoes.forEach((atracao) => {

            //Card 

            const card = templateCard.content.firstElementChild.cloneNode(true); 
            card.dataset.id = atracao.id;

            // Imagem da atração
            const imagem = card.querySelector(".card-imagem");

            imagem.src = atracao.link_imagem || "/publico/img/semImagem.jpg";

            imagem.alt = atracao.link_imagem? atracao.nome  : "Imagem não cadastrada";

            imagem.onerror = function() {
            this.onerror = null;
            this.src = "/publico/img/semImagem.jpg";
            };

            card.querySelector(".card-titulo").textContent = atracao.nome;
            card.querySelector(".card-resumo").textContent = atracao.resumo || "Conheça essa atração do nosso museu!";
            card.querySelector(".card-obras").textContent = "Quantidade de obras: " + (atracao.qtd_obras ?? 0);

            card.querySelector(".botao-detalhes").addEventListener("click", () => {
                mostrarDetalhesAtracao(atracao);
            });

            card.querySelector(".botao-escolher").addEventListener("click", () => {
                escolherAtracao(atracao);
            });

            containerAtracoes.appendChild(card);
          
        });

    } catch(erro){
        console.error("Erro ao carregar atrações", erro); 

        containerAtracoes.textContent = "Não foi possível carregar atrações"; 

    }

}

function escolherAtracao(atracao) {
    if (etapa === 1) {
        origem = {
            tipo: "atracao",
            id: atracao.id,
            nome: atracao.nome
        };

        etapa = 2;

    } else if (etapa === 2) {
        destino = {
            id: atracao.id,
            nome: atracao.nome
        };

        etapa = 3;

        registrarAcesso(destino.id);

        
        enviarRota();
        
    }

    atualizarTela();
}

async function registrarAcesso(atracaoId) {
    try {
        const resposta = await fetch("/registrar-acesso", {
            method: "POST",
            headers: { "Content-Type": "application/json" },
            body: JSON.stringify({ atracao_id: atracaoId })
        });
        const resultado = await resposta.json();
        if (!resposta.ok) throw new Error(resultado.mensagem);
    } catch (erro) {
        console.error("Erro ao registrar escolha:", erro);
    }
}



async function mostrarDetalhesAtracao(atracao) {

    const imagem = document.getElementById("imagem-detalhes");
    const listaObras = document.getElementById("lista-obras");

    imagem.src = atracao.link_imagem || "/publico/img/imagem-indisponivel.jpg";
    imagem.alt = atracao.nome;

    document.getElementById("titulo-detalhes").textContent = atracao.nome;
    document.getElementById("resumo-detalhes").textContent =
        atracao.resumo || "Conheça essa atração do nosso museu!";

    // Mostra uma mensagem enquanto busca as obras.
    listaObras.innerHTML = "<p>Carregando obras...</p>";

    modalDetalhes.hidden = false;

    try {
        const resposta = await fetch("/obras");

        if (!resposta.ok) {
            throw new Error("Não foi possível buscar as obras.");
        }

        const obras = await resposta.json();

        // Mostra somente as obras relacionadas à atração selecionada.
        const obrasAtracao = obras.filter(obra =>
            obra.atracao === atracao.nome
        );

        listaObras.innerHTML = "";

        if (obrasAtracao.length === 0) {
            listaObras.innerHTML = "<p>Nenhuma obra cadastrada nesta atração.</p>";
            return;
        }

        obrasAtracao.forEach(obra => {

            const cardObra = document.createElement("div");
            cardObra.classList.add("card-obra-publica");
            const imagemObra = document.createElement("img");

            imagemObra.src = obra.imagem_url || "/publico/img/semImagem.jpg";
            imagemObra.alt = obra.titulo || "Imagem da obra";

            // Se a imagem não carregar, mostra a imagem padrão.
            imagemObra.onerror = function() {
                this.onerror = null;
                this.src = "/publico/img/semImagem.jpg";
            };

            const tituloObra = document.createElement("h4");
            tituloObra.textContent = obra.titulo || "Obra sem título";

            const artistaObra = document.createElement("p");
            artistaObra.textContent = "Artista: " + (obra.artista || "Não informado");

            const anoObra = document.createElement("p");
            anoObra.textContent = "Ano: " + (obra.ano || "Não informado");

            const descricaoObra = document.createElement("p");
            descricaoObra.textContent = obra.descricao || "Descrição não disponível.";

            const curiosidadesObra = document.createElement("p");
            curiosidadesObra.textContent =
                "Curiosidades: " + (obra.curiosidades || "Não disponível.");

            cardObra.appendChild(imagemObra);
            cardObra.appendChild(tituloObra);
            cardObra.appendChild(artistaObra);
            cardObra.appendChild(anoObra);
            cardObra.appendChild(descricaoObra);
            cardObra.appendChild(curiosidadesObra);

            listaObras.appendChild(cardObra);
        });

    } catch (erro) {
        console.error("Erro ao carregar obras:", erro);
        listaObras.innerHTML = "<p>Não foi possível carregar as obras.</p>";
    }
}


// Só liga/desliga o que já existe no HTML
function atualizarTela() {
    // indicador de passos
    document.querySelectorAll(".passo").forEach((passo) => {
        const numero = Number(passo.dataset.passo);
        passo.classList.toggle("ativo", numero === etapa);
        passo.classList.toggle("concluido", numero < etapa);
    });

    // seções
    secaoAtracoes.hidden = etapa === 3;
    secaoEstrela.hidden = etapa !== 3;

    // textos e blocos de cada etapa
    tituloEtapa.textContent = etapa === 1 ? "De onde você vai partir?" : "Para onde você quer ir?";
    entradaFixa.hidden = etapa !== 1;
    subtituloAtracoes.hidden = etapa !== 1;
    resumoRota.hidden = etapa !== 2;

    if (origem) origemNome.textContent = origem.nome;
    if (origem && destino) rotaResumo.textContent = `${origem.nome} → ${destino.nome}`;

    // cards: texto do botão e desabilitar a atração de origem
    document.querySelectorAll(".card-atracao").forEach((card) => {
        const ehOrigem = etapa === 2 && origem?.tipo === "atracao" && String(origem.id) === card.dataset.id;

        const botao = card.querySelector(".botao-escolher");
        botao.textContent = etapa === 1 ? "Partir daqui" : "Ir para cá";
        botao.disabled = ehOrigem;
        card.classList.toggle("desabilitado", ehOrigem);
    });
}

async function enviarRota() {
    try {
        const resposta = await fetch("/enviar-rota", {
            method: "POST",
            headers: {
                "Content-Type": "application/json"
            },
            body: JSON.stringify({
                origem: origem.tipo === "entrada" ? 0 : origem.id,
                destino: destino.id
            })
        });

        const resultado = await resposta.json();

        if (!resposta.ok) {
            throw new Error(resultado.erro || "Erro ao enviar rota");
        }

        console.log("Rota enviada:", resultado.mensagem);

    } catch (erro) {
        console.error("Erro ao enviar rota:", erro);
        alert("Não foi possível enviar a rota para a maquete.");
    }
}

carregarAtracoes(); 