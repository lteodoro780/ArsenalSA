# ArsenalSA

Mod para GTA San Andreas (PC, versão 1.0 US) com limite de armas, roda de seleção e mochila, inspirado no estilo do GTA VI.

*A work-in-progress GTA San Andreas mod (PC, 1.0 US) that adds a weapon limit, a selection wheel and a backpack. In-game text is in Brazilian Portuguese.*

> **Em desenvolvimento.** Versão atual: v0.3.3. Ainda não foi lançado em nenhum site de mods, e o nome é provisório.

![Prévia da roda](docs/imagens/previa-da-roda.png)

*Prévia feita fora do jogo. No jogo, os números nos quadrados dão lugar aos ícones de armas do próprio GTA.*

## O que faz

- **Limite de armas:** o CJ carrega 1 pistola e 2 armas longas. O que passa disso fica guardado em casa e pode ser pego de volta perto do disquete de salvar.
- **Roda:** segurar L1 ou TAB abre a roda em câmera lenta, com as abas Armas, Acessórios, Mochila e Casa.
- **Acessórios:** bonés, bandanas, óculos, chapéus e capacetes já comprados podem ser trocados na hora.
- **Mochila:** guarda lanches comprados nas lanchonetes, o paraquedas e os óculos especiais.
- **Progresso por save:** as armas de casa e a mochila ficam em um arquivo próprio para cada save.

O limite não vale durante as missões.

## Comandos

| Controle | Teclado | O que faz |
| --- | --- | --- |
| Segurar L1 | Segurar TAB | Abre a roda; soltar escolhe |
| Toque no L1 | | Guarda ou saca a arma |
| R1 | Botão direito | Troca de aba |
| L2 / R2 | Rodinha | Passa os itens do mesmo espaço |
| Bolinha | Clique | Muda o jeito de usar o acessório |
| Segurar seta para baixo | I | Mostra o status do jogo |
| Seta para a direita | | Detona os explosivos armados |

Os principais botões e limites podem ser mudados em `ArsenalSA.ini`.

## Como o código está organizado

O mod é um `.asi` (uma DLL de 32 bits carregada pelo jogo), escrito em C++17.

| Arquivo | Conteúdo |
| --- | --- |
| `src/logic.h` | Regras do mod, sem dependência do jogo |
| `src/ArsenalSA.cpp` | Ligação com o jogo: memória, desvios de função, desenho, comandos e saves |
| `src/test.cpp` | Testes automáticos das regras de `logic.h` |
| `src/icons.py` | Gera `icons.h`, com os ícones de acessórios e lanches |
| `src/ArsenalSA.ini` | Configurações |

## Compilar e testar

Testes das regras, em qualquer sistema com g++:

```sh
cd src
g++ -std=c++17 test.cpp -o testes && ./testes
```

O mod, com MinGW de 32 bits:

```sh
cd src
i686-w64-mingw32-g++ -std=c++17 -O2 -shared -static -mstackrealign -fno-exceptions -fno-rtti -s ArsenalSA.cpp -o ArsenalSA.asi -Wl,--kill-at
```

Para instalar, faça uma cópia dos saves e copie `ArsenalSA.asi` e `ArsenalSA.ini` para `modloader\ArsenalSA`, na pasta do jogo. É preciso ter um ASI Loader e o Mod Loader.

## Estado dos testes

- **Visto no jogo, na v0.3.1:** roda, troca de acessórios, limite de armas e paraquedas.
- **Só em simulação:** guardar e comer lanches e o uso com skins que trocam o modelo do CJ.
- **Falta ver no jogo:** comprar um acessório em loja e pegar de volta uma arma guardada em casa.
- **Planejado:** registro de carros na oficina e porta-malas por carro.

## Autoria e uso de IA

O código, os ícones e os textos foram feitos com inteligência artificial (Claude, da Anthropic). As ideias, as decisões e os testes no jogo são de theosx, autor do mod.

Este repositório não contém arquivos do jogo nem de outros mods. Projeto gratuito de fã, sem ligação com a Rockstar Games nem com a Take-Two.

Do mesmo autor: [HeatSA](https://github.com/lteodoro780/HeatSA).
