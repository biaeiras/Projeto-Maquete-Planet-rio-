//CADASTRO
const botaoabrir = document.getElementById("abrir-mapa");
const botaoCancelar = document.getElementById("cancelar-mapa");
const botaoConfirmar = document.getElementById("confirmar-localizacao");

const areaMapa = document.getElementById("area-mapa"); 
const mapa = document.getElementById("mapa"); 
const marcador = document.getElementById("marcador");
const marcadoresExistentes = document.getElementById("marcadores-existentes");

const posicao = document.getElementById("posicao");
const textoLocalizacao = document.getElementById("texto-localizacao");
const campoX = document.getElementById("coordenada-x");
const campoY = document.getElementById("coordenada-y");

const campoRaio = document.getElementById("campo-raio");
const campoRaioEdicao = document.getElementById("raio-edicao");
const circuloRaio = document.getElementById("circulo-raio");

const localizacaoEscolhida = document.getElementById("localizacao-escolhida");
const resumoLocalizacao = document.getElementById("resumo-localizacao");

const formulario = document.getElementById("formulario-atracao")
const modalEdicao = document.getElementById("modal-edicao"); 
const botaoFecharModal = document.getElementById("fechar-modal");
const botaoCancelarEdicao = document.getElementById("cancelar-edicao");
const formularioEdicao = document.getElementById("formulario-edicao"); 

const botaoSair = document.getElementById("botao-sair"); 

const mapaObras = document.getElementById("mapa-obras");

const botaoSalvarCoordenadas = document.getElementById("botao-salvar-coordenadas");

const campoLed = document.getElementById("campo-led");
const campoLedEdicao = document.getElementById("led-edicao");

const campoCor = document.getElementById("campo-cor");
const campoCorEdicao = document.getElementById("cor-edicao");

let coordenadasObras = [];
let dadosAtracaoObras = null;



let coordenadaX = null;
let coordenadaY = null;

//EDICAO

const botaoAbrirMapaEdicao = document.getElementById("abrir-mapa-edicao");
const botaoCancelarMapaEdicao = document.getElementById("cancelar-mapa-edicao");
const botaoConfirmarMapaEdicao = document.getElementById("confirmar-localizacao-edicao");

const areaMapaEdicao = document.getElementById("area-mapa-edicao");
const mapaEdicao = document.getElementById("mapa-edicao");
const marcadorEdicao = document.getElementById("marcador-edicao");

const posicaoEdicao = document.getElementById("posicao-edicao");
const textoLocalizacaoEdicao = document.getElementById("texto-localizacao-edicao");

const campoXEdicao = document.getElementById("coordenada-x-edicao");
const campoYEdicao = document.getElementById("coordenada-y-edicao");

const marcadoresExistentesEdicao = document.getElementById("marcadores-existentes-edicao");
// Coordenadas próprias do mapa de edição
let coordenadaXEdicao = null;
let coordenadaYEdicao = null;

let idAtracaoEditando= null; 

//MODAL CONFIGURAÇÃO DO MAPA

const modalConfigurarMapa = document.getElementById("modal-configurar-mapa"); 
const botaoConfigurarMapa = document.getElementById("botao-configurar-mapa"); 
const botaoFecharMapa= document.getElementById("fechar-modal-mapa"); 
const botaoCancelarMapa = document.getElementById("cancelar-mapa-config");
const arquivoMapa = document.getElementById("arquivo-mapa"); 
const preVisualizacaoMapa = document.getElementById("previsualizacao-mapa"); 
const botaoSalvarMapa = document.getElementById("salvar-mapa"); 


const seletorAtracaoObras = document.getElementById("seletor-atracao-obras");

seletorAtracaoObras.addEventListener("change", () => {
    carregarObras();
    carregarMapaObras();
});

//abrir ou fechar o mapa
botaoabrir.addEventListener("click", () => {
    areaMapa.hidden = !areaMapa.hidden; 

    if(!areaMapa.hidden){
      mostrarMarcadoresExistentes(); 
    }
});

mapa.addEventListener("click", (evento) => {

  if (document.querySelector("#lista-obras input:checked")) {
        return;
    }
  const retangulo = mapa.getBoundingClientRect();

  coordenadaX =((evento.clientX - retangulo.left) / retangulo.width) * 100;

  coordenadaY = ((evento.clientY - retangulo.top) / retangulo.height) * 100;

  // Mostra o marcador no local clicado
  marcador.style.left = coordenadaX + "%";
  marcador.style.top = coordenadaY + "%";
  marcador.style.display = "block";


  const raio = Number(campoRaio.value);

  if (raio > 0) {
      const retangulo = mapa.getBoundingClientRect();
      const raioPixels = (raio / 100) * Math.min(retangulo.width, retangulo.height);
      const diametro = raioPixels * 2;

      circuloRaio.style.width = diametro + "px";
      circuloRaio.style.height = diametro + "px";
      circuloRaio.style.left = coordenadaX + "%";
      circuloRaio.style.top = coordenadaY + "%";
      circuloRaio.style.display = "block";
  }
    

  posicao.textContent =  `Ponto escolhido: X = ${coordenadaX.toFixed(1)}%, Y = ${coordenadaY.toFixed(1)}%`;

  //o botaõ de confirmar inicia como disabled, a partir do momento q o usuário clica em um ponto o botão é liberado 
  botaoConfirmar.disabled = false; 
});

botaoConfirmar.addEventListener("click", () => {
  if (coordenadaX === null || coordenadaY === null) {
    alert("Clique em um ponto do mapa primeiro.");
    return;
  }

  // Preenche os campos que serão enviados ao backend
  campoX.value = coordenadaX.toFixed(2);
  campoY.value = coordenadaY.toFixed(2);

  // Mostra uma confirmação amigável no formulário
  textoLocalizacao.textContent = "Localização selecionada no mapa";

  resumoLocalizacao.textContent =`X: ${coordenadaX.toFixed(1)}% | Y: ${coordenadaY.toFixed(1)}%`;

  localizacaoEscolhida.hidden = false;

  areaMapa.hidden = true; 
});

botaoCancelar.addEventListener("click", () => {
  areaMapa.hidden = true; 
})

formulario.addEventListener("submit", async(evento) => {evento.preventDefault(); 

  const nome = document.getElementById("campo-nome").value; 
  const raio = campoRaio.value;
  const coordenadaX = document.getElementById("coordenada-x").value; 
  const coordenadaY = document.getElementById("coordenada-y").value; 
  const led = Number(campoLed.value);

  //pega a localização das atrações já cadastradas no banco 
  const respostaAtracoes = await fetch("http://127.0.0.1:5000/atracoes");
  const atracoesExistentes=  await respostaAtracoes.json(); 

  console.log("Coordenadas escolhidas:", coordenadaX, coordenadaY);
  console.log("Atrações existentes:", atracoesExistentes);

  if(verificarLocalizacaoOcupada(Number(coordenadaX), Number(coordenadaY), atracoesExistentes)) {
    alert("Esse local está muito próximo de outra atração. Escolha outro ponto.")
    return; 
  }

  console.log(
    "Local ocupado?",
    verificarLocalizacaoOcupada(
        Number(coordenadaX),
        Number(coordenadaY),
        atracoesExistentes
    )
  );

  const dados = {
    nome: nome, 
    raio: Number(raio), 
    led: led,
    cor: campoCor.value,
    coordenada_x: Number(coordenadaX), 
    coordenada_y: Number(coordenadaY)
  }; 

  try {
    const resposta = await fetch("http://127.0.0.1:5000/atracoes", {
        method: "POST",
        headers: {
            "Content-Type": "application/json"
        },
        body: JSON.stringify(dados)
    });

    const resultado = await resposta.json(); 

    if(resposta.ok){
      alert("Atração cadastrada com sucesso!"); 
      console.log(resultado);

      formulario.reset(); 
      carregarAtracoes();
      carregarAtracoesNoSeletor();
      mostrarMarcadoresExistentes();
      
    }
    else{
      alert(resultado.mensagem);
    }


  } 
  catch(erro){
    console.error("Erro na comunicação com a API", erro); 
    alert("Não foi possível conectar ao servidor");
  }
})

formularioEdicao.addEventListener("submit", async(evento) => {evento.preventDefault(); 

  const nome = document.getElementById("nome-edicao").value; 
  const raio = campoRaioEdicao.value;

  const coordenadaX = document.getElementById("coordenada-x-edicao").value; 
  const coordenadaY = document.getElementById("coordenada-y-edicao").value; 
  const led = Number(campoLedEdicao.value);

  const dados = {
    nome: nome, 
    raio: Number(raio),
    led: led,
    cor: campoCorEdicao.value,
    coordenada_x: Number(coordenadaX), 
    coordenada_y: Number(coordenadaY)
  }; 

  try {
    const resposta = await fetch(`http://127.0.0.1:5000/atracoes/${idAtracaoEditando}`, {
        method: "PUT",
        headers: {
            "Content-Type": "application/json"
        },
        body: JSON.stringify(dados)
    });

    const resultado = await resposta.json(); 

    if(resposta.ok){
      alert("Atração atualizada com sucesso!"); 
      console.log(resultado);

      fecharModalEdicao(); 
      carregarAtracoes(); 
      mostrarMarcadoresExistentes();
    }
    else{
      alert(resultado.mensagem);
    }


  } 
  catch(erro){
    console.error("Erro na comunicação com a API", erro); 
    alert("Não foi possível conectar ao servidor");
  }
})

arquivoMapa.addEventListener("change", ()=>{
  const arquivo = arquivoMapa.files[0];
  if (arquivo) {
        const urlImagem = URL.createObjectURL(arquivo);

        preVisualizacaoMapa.src = urlImagem;
        botaoSalvarMapa.disabled = false;
    } else {
        botaoSalvarMapa.disabled = true;
    }

});


async function carregarAtracoes() {

    const listaAtracoes = document.getElementById("lista-atracoes");

    try {
        const resposta = await fetch("http://127.0.0.1:5000/atracoes");

        const atracoes = await resposta.json();

        listaAtracoes.innerHTML = "";

        atracoes.forEach((atracao) => {

            const linha = document.createElement("tr");

            linha.dataset.id = atracao.id;

            linha.innerHTML = `
                <td>${atracao.nome}</td>

                <td class="opcoes">
                    <button type="button" class="btn-editar" aria-label="Editar atração">
                        <img class="icone-editar-atracao" src="img/editar.png" alt="Editar atração">
                    </button>

                    <button type="button" class="btn-excluir" aria-label="Excluir atração">
                        <img class="icone-excluir-atracao" src="img/excluir.png" alt="Excluir atração">
                    </button>
                </td>
            `;

            const botaoEditar = linha.querySelector(".btn-editar");

            botaoEditar.addEventListener("click", () => {

                const modal = document.getElementById("modal-edicao");

                idAtracaoEditando = atracao.id; 

                document.getElementById("nome-edicao").value = atracao.nome;

                campoRaioEdicao.value = atracao.raio;
                campoLedEdicao.value = atracao.led;
                campoCorEdicao.value = atracao.cor;
                document.getElementById("coordenada-x-edicao").value = atracao.coordenada_x;
                document.getElementById("coordenada-y-edicao").value = atracao.coordenada_y;

                document.getElementById("texto-localizacao-edicao").textContent = `X: ${atracao.coordenada_x}% | Y: ${atracao.coordenada_y}%`;

                modal.hidden = false;
            });

            const botaoExcluir = linha.querySelector(".btn-excluir");

            botaoExcluir.addEventListener("click", async () => {

                const confirmar = confirm(`Deseja excluir a atração ${atracao.nome}?`);

                if (!confirmar) {
                    return;
                }

                try {
                    const resposta = await fetch(
                        `http://127.0.0.1:5000/atracoes/${atracao.id}`,
                        {
                            method: "DELETE"
                        }
                    );

                    const resultado = await resposta.json();

                    if (resposta.ok) {
                        alert("Atração excluída com sucesso!");
                        carregarAtracoes();
                        mostrarMarcadoresExistentes(); 
                    } else {
                        alert(resultado.mensagem);
                    }

                } catch (erro) {
                    console.error("Erro ao excluir atração:", erro);
                    alert("Não foi possível excluir a atração.");
                }
            });

            listaAtracoes.appendChild(linha);
        });

    } catch (erro) {
        console.error("Erro ao carregar atrações:", erro);
    }
}


function fecharModalEdicao(){
  modalEdicao.hidden = true;
}


carregarAtracoes();
carregarAtracoesNoSeletor();
carregarObras();
botaoFecharModal.addEventListener("click", fecharModalEdicao); 

botaoCancelarEdicao.addEventListener("click", fecharModalEdicao);

//abrir ou fechar o mapa de edicao
botaoAbrirMapaEdicao.addEventListener("click", () => {
  areaMapaEdicao.hidden = !areaMapaEdicao.hidden; 

  if (!areaMapaEdicao.hidden) {
      mostrarMarcadoresExistentesEdicao();
  }

});

mapaEdicao.addEventListener("click", (evento) => {

    const retangulo = mapaEdicao.getBoundingClientRect();

    coordenadaXEdicao = ((evento.clientX - retangulo.left) / retangulo.width) * 100;

    coordenadaYEdicao = ((evento.clientY - retangulo.top) / retangulo.height) * 100;

    // Mostra o marcador no local clicado
    marcadorEdicao.style.left = coordenadaXEdicao + "%";
    marcadorEdicao.style.top = coordenadaYEdicao + "%";
    marcadorEdicao.style.display = "block";

    posicaoEdicao.textContent = `Ponto escolhido: X = ${coordenadaXEdicao.toFixed(1)}%, Y = ${coordenadaYEdicao.toFixed(1)}%`;

    botaoConfirmarMapaEdicao.disabled = false;
});

botaoCancelarMapaEdicao.addEventListener("click", () => {
  areaMapaEdicao.hidden = true; 
})

botaoConfirmarMapaEdicao.addEventListener("click", () => {
  if (coordenadaXEdicao  === null || coordenadaYEdicao  === null) {
    alert("Clique em um ponto do mapa primeiro.");
    return;
  }

  // Preenche os campos que serão enviados ao backend
  campoXEdicao.value = coordenadaXEdicao.toFixed(2);
  campoYEdicao.value = coordenadaYEdicao.toFixed(2);

 
  textoLocalizacaoEdicao.textContent =`Nova localização: X: ${coordenadaXEdicao.toFixed(1)}% | Y: ${coordenadaYEdicao.toFixed(1)}%`;

  areaMapaEdicao.hidden = true;
});

botaoSair.addEventListener("click", () => {
  window.location.href= "/logout"; 
})

botaoConfigurarMapa.addEventListener("click", () => {
    modalConfigurarMapa.hidden = false;
});

botaoFecharMapa.addEventListener("click", () => {
    modalConfigurarMapa.hidden = true;
});

botaoCancelarMapa.addEventListener("click", () => {
    modalConfigurarMapa.hidden = true;
});


//Não permitir que outra atração seja cadastrada no mesmo lugar

function verificarLocalizacaoOcupada(x, y, atracoes, idIgnorado = null){
  const distanciaMinimia = 3; 

  for(const atracao of atracoes){

    //Ignorar a atração atual quando estiver no modo editar 

    if(atracao.id === idIgnorado){
      continue; 
    }

    const diferencaX = x - atracao.coordenada_x; 
    const diferencaY = y - atracao.coordenada_y; 

    //distancia 

    const distancia = Math.sqrt(diferencaX ** 2 + diferencaY **2); 

    if(distancia < distanciaMinimia){
      return true; 
    }
  }
  return false; 
}

async function mostrarMarcadoresExistentes(){
  try{
    const resposta = await fetch("http://127.0.0.1:5000/atracoes"); 
    const atracoes = await resposta.json(); 

    marcadoresExistentes.innerHTML = ""; 

    atracoes.forEach((atracao) => {
      const marcadorVerde = document.createElement("div"); 

      marcadorVerde.classList.add("marcador-existente"); 

      marcadorVerde.style.left = atracao.coordenada_x + "%";
      marcadorVerde.style.top = atracao.coordenada_y + "%";

      marcadoresExistentes.appendChild(marcadorVerde);

    });
  }catch (erro) {
        console.error("Erro ao mostrar marcadores:", erro);
    }
}

async function mostrarMarcadoresExistentesEdicao() {
    try {
        const resposta = await fetch("http://127.0.0.1:5000/atracoes");
        const atracoes = await resposta.json();

        marcadoresExistentesEdicao.innerHTML = "";

        atracoes.forEach((atracao) => {
            const marcadorVerde = document.createElement("div");

            marcadorVerde.classList.add("marcador-existente");

            marcadorVerde.style.left = atracao.coordenada_x + "%";
            marcadorVerde.style.top = atracao.coordenada_y + "%";

            marcadoresExistentesEdicao.appendChild(marcadorVerde);
        });

    } catch (erro) {
        console.error("Erro ao mostrar marcadores no mapa de edição:", erro);
    }
}

botaoSalvarMapa.addEventListener("click", async () => {
    const arquivo = arquivoMapa.files[0];

    if (!arquivo) {
        alert("Selecione uma imagem primeiro.");
        return;
    }

    const dados = new FormData();
    dados.append("imagem", arquivo);

    try {
        const resposta = await fetch("/mapa", {
            method: "POST",
            body: dados
        });

        const resultado = await resposta.json();

        if (resposta.ok) {
            alert("Mapa atualizado com sucesso!");

            modalConfigurarMapa.hidden = true;

            // Atualiza as imagens dos dois mapas
            document.querySelectorAll("#mapa img, #mapa-edicao img").forEach(imagem => {
                imagem.src = "/mapa-atual?t=" + Date.now();
            });

            arquivoMapa.value = "";
            botaoSalvarMapa.disabled = true;

        } else {
            alert(resultado.mensagem);
        }

    } catch (erro) {
        console.error("Erro ao salvar mapa:", erro);
        alert("Não foi possível salvar o mapa.");
    }
});

async function carregarAtracoesNoSeletor() {
    const seletor = document.getElementById("seletor-atracao-obras");

    try {
        const resposta = await fetch("http://127.0.0.1:5000/atracoes");
        const atracoes = await resposta.json();

        seletor.innerHTML = '<option value="">Escolha uma atração</option>';

        atracoes.forEach((atracao) => {
            const opcao = document.createElement("option");

            opcao.value = atracao.id;
            opcao.textContent = atracao.nome;

            seletor.appendChild(opcao);
        });

    } catch (erro) {
        console.error("Erro ao carregar atrações no seletor:", erro);
    }
}


async function carregarObras() {
    const listaObras = document.getElementById("lista-obras");
    const seletor = document.getElementById("seletor-atracao-obras");
    const marcadoresObras = document.getElementById("marcadores-obras");

    // Limpa os dados e marcadores anteriores.
    coordenadasObras = [];
    marcadoresObras.innerHTML = "";
    listaObras.innerHTML = "";

    if (seletor.value === "") {
        listaObras.innerHTML = "Selecione uma atração primeiro.";
        return;
    }

    try {
        const resposta = await fetch("http://127.0.0.1:5000/obras");
        const obras = await resposta.json();

        const atracaoSelecionada =
            seletor.options[seletor.selectedIndex].text;

        // PRIMEIRA ETAPA: recuperar as posições salvas no banco.
        let numero = 1;

        obras.forEach((obra) => {

            if (obra.atracao !== atracaoSelecionada) {
                return;
            }

            if (
                obra.coordenada_x !== null &&
                obra.coordenada_y !== null
            ) {

                coordenadasObras.push({
                    id: obra.id,
                    numero: numero,
                    x: Number(obra.coordenada_x),
                    y: Number(obra.coordenada_y)
                });

                const marcador = document.createElement("div");
                marcador.classList.add("marcador-obra");
                marcador.dataset.id = obra.id;
                marcador.textContent = numero;
                marcador.style.left = obra.coordenada_x + "%";
                marcador.style.top = obra.coordenada_y + "%";

                marcadoresObras.appendChild(marcador);

                numero++;
            }
        });

        // SEGUNDA ETAPA: montar a lista de obras.
        obras.forEach((obra) => {

            if (obra.atracao !== atracaoSelecionada) {
                return;
            }

            const jaPosicionada = coordenadasObras.some(
                item => item.id === obra.id
            );

            const item = document.createElement("div");
            item.classList.add("item-obra");

            const checkbox = document.createElement("input");
            checkbox.type = "checkbox";
            checkbox.value = obra.id;
            checkbox.checked = false;
            checkbox.disabled = jaPosicionada;

            const label = document.createElement("label");
            label.appendChild(checkbox);
            label.appendChild(
                document.createTextNode(
                    ` ${obra.titulo} - ${obra.artista}`
                )
            );

            const botaoAlterar = document.createElement("button");
            botaoAlterar.type = "button";
            botaoAlterar.textContent = "Alterar posição";
            botaoAlterar.hidden = !jaPosicionada;

            botaoAlterar.addEventListener("click", () => {

                const posicaoAntiga = coordenadasObras.find(
                    item => item.id === obra.id
                );

                if (posicaoAntiga) {
                    checkbox.dataset.numero = posicaoAntiga.numero;
                }

                // Remove a posição antiga da lista.
                coordenadasObras = coordenadasObras.filter(
                    item => item.id !== obra.id
                );

                // Remove o marcador antigo do mapa.
                const marcadorAntigo = document.querySelector(
                    `#marcadores-obras [data-id="${obra.id}"]`
                );

                if (marcadorAntigo) {
                    marcadorAntigo.remove();
                }

                // Libera a seleção da obra novamente.
                checkbox.disabled = false;
                checkbox.checked = true;

                // Esconde o botão enquanto a nova posição não for escolhida.
                botaoAlterar.hidden = true;
            });

            checkbox.addEventListener("change", () => {

                if (checkbox.checked) {
                    document.querySelectorAll(
                        "#lista-obras input[type='checkbox']"
                    ).forEach(outro => {

                        if (outro !== checkbox) {
                            outro.checked = false;
                        }
                    });
                }
            });

            item.appendChild(label);
            item.appendChild(botaoAlterar);

            listaObras.appendChild(item);
        });

    } catch (erro) {
        console.error("Erro ao carregar obras:", erro);
    }
}



async function carregarMapaObras() {
    const mapaObras = document.getElementById("mapa-obras");
    const circulo = document.getElementById("circulo-raio-obras");
    const marcadores = document.getElementById("marcadores-atracoes-obras");
    const idAtracao = seletorAtracaoObras.value;

    marcadores.innerHTML = "";
    circulo.style.display = "none";

    if (idAtracao === "") {
        return;
    }

    try {
        const resposta = await fetch("http://127.0.0.1:5000/atracoes");
        const atracoes = await resposta.json();

        const atracao = atracoes.find(item => item.id == idAtracao);

        dadosAtracaoObras = atracao;

        if (!atracao) {
            return;
        }

        mapaObras.style.transform = "none";

        // Mantém o mapa inteiro visível, sem zoom ou recorte.
        mapaObras.style.width = "100%";
        mapaObras.style.left = "0";
        mapaObras.style.top = "0";

        // Mostra o marcador da atração selecionada.
        const marcador = document.createElement("div");
        marcador.classList.add("marcador-existente");
        marcador.style.left = atracao.coordenada_x + "%";
        marcador.style.top = atracao.coordenada_y + "%";

        marcadores.appendChild(marcador);

        // Desenha o círculo usando a mesma escala do mapa de cadastro.
        const retangulo = mapaObras.getBoundingClientRect();

        const raioPixels = (Number(atracao.raio) / 100) *
            Math.min(retangulo.width, retangulo.height);

        circulo.style.width = (raioPixels * 2) + "px";
        circulo.style.height = (raioPixels * 2) + "px";
        circulo.style.left = atracao.coordenada_x + "%";
        circulo.style.top = atracao.coordenada_y + "%";
        circulo.style.display = "block";

        // Aplica zoom e centraliza a atração selecionada.
        const areaVisualizacao = document.querySelector(".visualizacao-mapa-obras");

        const zoom = 2;

        const larguraMapa = mapaObras.offsetWidth;
        const alturaMapa = mapaObras.offsetHeight;

        const centroX = (Number(atracao.coordenada_x) / 100) * larguraMapa;
        const centroY = (Number(atracao.coordenada_y) / 100) * alturaMapa;

        const deslocamentoX = (areaVisualizacao.clientWidth / 2) - (centroX * zoom);
        const deslocamentoY = (areaVisualizacao.clientHeight / 2) - (centroY * zoom);

        mapaObras.style.transform = `translate(${deslocamentoX}px, ${deslocamentoY}px) scale(${zoom})`;
                

    } catch (erro) {
        console.error("Erro ao carregar o mapa das obras:", erro);
    }
}

mapaObras.addEventListener("click", (evento) => {

    const obraSelecionada = document.querySelector(
        "#lista-obras input:checked:not(:disabled)"
    );

    if (!obraSelecionada) {
        alert("Selecione uma obra primeiro.");
        return;
    }

    if (!dadosAtracaoObras) {
        alert("Selecione uma atração primeiro.");
        return;
    }

    const retangulo = mapaObras.getBoundingClientRect();

    const x = ((evento.clientX - retangulo.left) / retangulo.width) * 100;
    const y = ((evento.clientY - retangulo.top) / retangulo.height) * 100;

    // Calcula a distância entre o clique e o centro da atração.
    const diferencaX = (x - Number(dadosAtracaoObras.coordenada_x)) / 100 * retangulo.width;
    const diferencaY = (y - Number(dadosAtracaoObras.coordenada_y)) / 100 * retangulo.height;

    const distancia = Math.sqrt(diferencaX ** 2 + diferencaY ** 2);

    const raioPixels = (Number(dadosAtracaoObras.raio) / 100) *
        Math.min(retangulo.width, retangulo.height);

    if (distancia > raioPixels) {
        alert("Não é possível posicionar a obra fora da área da atração!");
        return;
    }

    const idObra = Number(obraSelecionada.value);

    const numeroObra = checkboxNumero();

    function checkboxNumero() {
          if (obraSelecionada.dataset.numero) {
              return Number(obraSelecionada.dataset.numero);
          }

          return Math.max(0, ...coordenadasObras.map(item => item.numero)) + 1;
      }

    // Verifica se já existe uma obra muito próxima desse ponto.
    const distanciaMinima = 3;

    for (const obra of coordenadasObras) {

        const diferencaX = (x - obra.x) / 100 * retangulo.width;
        const diferencaY = (y - obra.y) / 100 * retangulo.height;

        const distanciaObras = Math.sqrt(
            diferencaX ** 2 + diferencaY ** 2
        );

        if (distanciaObras < (distanciaMinima / 100) * Math.min(retangulo.width, retangulo.height)) {
            alert("Esse local está muito próximo de outra obra. Escolha outro ponto.");
            return;
        }
    }

    // Guarda a nova posição.
    coordenadasObras.push({
        id: idObra,
        numero: numeroObra,
        x: Number(x.toFixed(2)),
        y: Number(y.toFixed(2))
    });

    // Cria o marcador da obra.
    const marcador = document.createElement("div");
    marcador.classList.add("marcador-obra");
    marcador.dataset.id = idObra;
    marcador.textContent = numeroObra;
    marcador.style.left = x + "%";
    marcador.style.top = y + "%";

    document.getElementById("marcadores-obras").appendChild(marcador);

    // Desmarca e bloqueia a obra posicionada.
    obraSelecionada.checked = false;
    obraSelecionada.disabled = true;

    // Mostra o botão para permitir alterar a posição.
    const item = obraSelecionada.closest(".item-obra");
    item.querySelector("button").hidden = false;
});

botaoSalvarCoordenadas.addEventListener("click", async () => {

    if (coordenadasObras.length === 0) {
        alert("Posicione pelo menos uma obra no mapa.");
        return;
    }

    try {
        const resposta = await fetch("http://127.0.0.1:5000/salvar-coordenadas-obras", {
            method: "POST",
            headers: {
                "Content-Type": "application/json"
            },
            body: JSON.stringify({
                obras: coordenadasObras
            })
        });

        const resultado = await resposta.json();

        if (!resposta.ok) {
            throw new Error(resultado.mensagem);
        }

        alert(resultado.mensagem);

    } catch (erro) {
        console.error("Erro ao salvar coordenadas:", erro);
        alert(erro.message || "Não foi possível salvar as coordenadas.");
    }

});