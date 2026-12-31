# Neo Geo no Dreamcast

**63 jogos de Neo Geo rodando no Sega Dreamcast, com código aberto.** São ports individuais, em GDI, feitos para o GDEMU: de The King of Fighters 94 a 2003, SVC Chaos, Metal Slug, Samurai Shodown, Fatal Fury, Garou, The Last Blade e muitos outros.

*[English version below](#english)*

> **Este repositório não traz ROMs, BIOS nem discos prontos.** Aqui está só o código: você usa os seus próprios arquivos e compila no seu computador. Por favor, não peça nem publique ROMs, BIOS ou discos prontos nas issues, nos pull requests ou nos forks.

## O que os ports têm
- Imagem em 320x240, ponto a ponto, desenhada pelo chip de vídeo do Dreamcast.
- Som do Z80 e do YM2610, com as amostras lidas do disco enquanto tocam.
- Tela de configuração para escolher MVS (fliperama) ou AES (console), a região e os botões. A escolha fica salva no VMU.
- Logo do jogo na tela do VMU.
- Ficha no gatilho L e atalho de golpe ou função no gatilho R, conforme o jogo.
- Start+A+B+X+Y por 1 segundo volta ao menu do Dreamcast.

Os controles de cada jogo estão no `README.md` da pasta dele.

## Como funciona
Cada pasta tem um motor que faz o papel da placa do Neo Geo. Durante a compilação, as partes mais usadas do programa do jogo, que é de um processador 68000, são convertidas para C na sua máquina. O resto passa por um interpretador. É isso que dá velocidade ao Dreamcast, e é por isso que a sua ROM é necessária para compilar. Os gráficos ficam no disco e são lidos conforme aparecem.

## Como compilar
1. No Linux (no Windows, use o Ubuntu pelo WSL), instale o KallistiOS. O passo a passo está no `leia.txt` de qualquer jogo.
2. Ponha a ROM e a BIOS (`neogeo.zip` ou `neogeo.7z`) na pasta `roms/` do jogo. Se for compilar vários, crie uma pasta `roms/` na raiz, que serve para todos.
3. Rode na pasta do jogo:
   ```
   bash compilar.sh
   ```
4. Copie a pasta `gdi/` que foi criada para uma pasta numerada do cartão do GDEMU.

Para compilar todos os jogos que tiverem ROM: `bash compilar-todos.sh`.

Os arquivos são conferidos pelo CRC-32. Se faltar algum, o script diz qual. A lista está no `leia.txt` de cada jogo.

## Compatibilidade
- Feito e testado para o **GDEMU**.
- **USB-GDROM:** o GDI não abre em alguns aparelhos. Converta para CDI com a ferramenta abaixo.
- **CD gravado:** não é recomendado. O leitor do console é lento para estes jogos.

## USB-GDROM: converter GDI em CDI
**[Abra o conversor](https://fabio14789.github.io/neogeo-dreamcast/gdi-para-cdi/gdi2cdi.html)** no navegador do computador e escolha a pasta do jogo. Para usar sem internet, baixe o arquivo [gdi2cdi.html](gdi-para-cdi/gdi2cdi.html). O arquivo `.cdi` é criado no seu computador, sem instalar nada e sem enviar nada para a internet.

Quem prefere a linha de comando usa `python3 gdi-para-cdi/gdi2cdi.py PASTA_DO_GDI`. A ferramenta serve para os jogos separados deste projeto; não converte coletâneas nem outros jogos.

## Quer modificar?
Fique à vontade para criar o seu fork. Cada pasta é independente e o `leia.txt` mostra onde mexer. Correções e melhorias são bem-vindas por pull request. Ao relatar um problema, diga o jogo, a fase, o modo (MVS ou AES) e o aparelho usado; uma foto ou um vídeo ajuda muito.

A licença é a GPL-3.0: quem distribuir uma versão modificada deve publicar também o código dela.

## Jogos
| Pasta | Jogo | ROM em `roms/` |
|---|---|---|
| [aof-dreamcast](aof-dreamcast) | Art of Fighting | aof |
| [aof2-dreamcast](aof2-dreamcast) | Art of Fighting 2 | aof2 |
| [aof3-dreamcast](aof3-dreamcast) | Art of Fighting 3 | aof3 |
| [blazstar-dreamcast](blazstar-dreamcast) | Blazing Star | blazstar |
| [breakrev-dreamcast](breakrev-dreamcast) | Breakers Revenge | breakrev |
| [fatfursp-dreamcast](fatfursp-dreamcast) | Fatal Fury Special | fatfursp |
| [fatfury1-dreamcast](fatfury1-dreamcast) | Fatal Fury | fatfury1 |
| [fatfury2-dreamcast](fatfury2-dreamcast) | Fatal Fury 2 | fatfury2 |
| [fatfury3-dreamcast](fatfury3-dreamcast) | Fatal Fury 3 | fatfury3 |
| [garou-dreamcast](garou-dreamcast) | Garou: Mark of the Wolves | garou |
| [kizuna-dreamcast](kizuna-dreamcast) | Kizuna Encounter | kizuna |
| [kof2000-dreamcast](kof2000-dreamcast) | The King of Fighters 2000 | kof2000 |
| [kof2001-dreamcast](kof2001-dreamcast) | The King of Fighters 2001 | kof2001 |
| [kof2002-dreamcast](kof2002-dreamcast) | The King of Fighters 2002 | kof2002 |
| [kof2003-dreamcast](kof2003-dreamcast) | KOF 2003 | kof2003 |
| [kof94-dreamcast](kof94-dreamcast) | The King of Fighters 94 | kof94 |
| [kof94te-dreamcast](kof94te-dreamcast) | KOF '94 Team Edit Edition v1.4.2 (kof94tea, hack de Matt Greer) | kof94hack |
| [kof95-dreamcast](kof95-dreamcast) | The King of Fighters 95 | kof95 |
| [kof95rp-dreamcast](kof95rp-dreamcast) | KOF'95 Remix Ultra 1.0 (kof95rp, hack) | kof95rp |
| [kof95sp-dreamcast](kof95sp-dreamcast) | The King of Fighters 95 Special (hack do GSC2007) | kof95sp + kof95 |
| [kof96-dreamcast](kof96-dreamcast) | The King of Fighters 96 | kof96 |
| [kof97-dreamcast](kof97-dreamcast) | The King of Fighters 97 | kof97 |
| [kof98-dreamcast](kof98-dreamcast) | The King of Fighters 98 | kof98 |
| [kof98eck-dreamcast](kof98eck-dreamcast) | The King of Fighters 98 Easy Combo Edition (hack do gunloc941) | kof98eck + kof98 |
| [kof99-dreamcast](kof99-dreamcast) | The King of Fighters 99 | kof99 |
| [lastblad-dreamcast](lastblad-dreamcast) | The Last Blade | lastblad |
| [lastbld2-dreamcast](lastbld2-dreamcast) | The Last Blade 2 | lastbld2 |
| [matrim-dreamcast](matrim-dreamcast) | Matrimelee | matrim |
| [mslug-dreamcast](mslug-dreamcast) | Metal Slug | mslug |
| [mslug2-dreamcast](mslug2-dreamcast) | Metal Slug 2 | mslug2 |
| [mslug3-dreamcast](mslug3-dreamcast) | Metal Slug 3 | mslug3 |
| [mslug4-dreamcast](mslug4-dreamcast) | Metal Slug 4 | mslug4 |
| [mslug5-dreamcast](mslug5-dreamcast) | Metal Slug 5 | mslug5 |
| [mslugx-dreamcast](mslugx-dreamcast) | Metal Slug X | mslugx |
| [neobombe-dreamcast](neobombe-dreamcast) | Neo Bomberman | neobombe |
| [ninjamas-dreamcast](ninjamas-dreamcast) | Ninja Master's | ninjamas |
| [pbobblen-dreamcast](pbobblen-dreamcast) | Puzzle Bobble | pbobblen |
| [preisle2-dreamcast](preisle2-dreamcast) | Prehistoric Isle 2 | preisle2 |
| [pulstar-dreamcast](pulstar-dreamcast) | Pulstar | pulstar |
| [rbff1-dreamcast](rbff1-dreamcast) | Real Bout Fatal Fury | rbff1 |
| [rbff2-dreamcast](rbff2-dreamcast) | Real Bout Fatal Fury 2 | rbff2 |
| [rbffspec-dreamcast](rbffspec-dreamcast) | Real Bout Fatal Fury Special | rbffspec |
| [rotd-dreamcast](rotd-dreamcast) | Rage of the Dragons | rotd |
| [samsh5sp-dreamcast](samsh5sp-dreamcast) | Samurai Shodown V Special | samsh5sp |
| [samsho-dreamcast](samsho-dreamcast) | Samurai Shodown | samsho |
| [samsho2-dreamcast](samsho2-dreamcast) | Samurai Shodown II | samsho2 |
| [samsho3-dreamcast](samsho3-dreamcast) | Samurai Shodown III | samsho3 |
| [samsho4-dreamcast](samsho4-dreamcast) | Samurai Shodown IV | samsho4 |
| [samsho5-dreamcast](samsho5-dreamcast) | Samurai Shodown V | samsho5 |
| [sengoku3-dreamcast](sengoku3-dreamcast) | Sengoku 3 | sengoku3 |
| [shocktr2-dreamcast](shocktr2-dreamcast) | Shock Troopers 2nd Squad | shocktr2 |
| [shocktro-dreamcast](shocktro-dreamcast) | Shock Troopers | shocktro |
| [sonicwi2-dreamcast](sonicwi2-dreamcast) | Aero Fighters 2 | sonicwi2 |
| [sonicwi3-dreamcast](sonicwi3-dreamcast) | Aero Fighters 3 | sonicwi3 |
| [ssideki3-dreamcast](ssideki3-dreamcast) | Super Sidekicks 3 | ssideki3 |
| [svc-dreamcast](svc-dreamcast) | SVC Chaos | svc |
| [svcsplus-dreamcast](svcsplus-dreamcast) | SVC Chaos Super Plus | svcsplus + svc |
| [turfmast-dreamcast](turfmast-dreamcast) | Neo Turf Masters | turfmast |
| [wakuwak7-dreamcast](wakuwak7-dreamcast) | Waku Waku 7 | wakuwak7 |
| [wh1-dreamcast](wh1-dreamcast) | World Heroes | wh1 |
| [wh2-dreamcast](wh2-dreamcast) | World Heroes 2 | wh2 |
| [whp-dreamcast](whp-dreamcast) | World Heroes Perfect | whp |
| [wjammers-dreamcast](wjammers-dreamcast) | Windjammers | wjammers |

## Créditos e licenças
- Código: GPL-3.0 ([LICENSE](LICENSE)).
- Comportamento da placa: segue o neogecomp (Tommy McLeroy, GPL-3.0) e o neogeorecomp (sp00nznet, MIT).
- Tabelas do YM2610: ymfm, de Aaron Giles (BSD-3-Clause, [LICENSE-ymfm.txt](LICENSE-ymfm.txt)).
- Proteções dos cartuchos: método e tabelas do MAME (BSD-3-Clause, [LICENSE-mame.txt](LICENSE-mame.txt)).
- Formato do CDI: segue o cdi4dc, de SiZiOUS (GPL-3.0).
- Compilado com o [KallistiOS](https://github.com/KallistiOS/KallistiOS).
- Hacks: KOF '94 Team Edit Edition, de Matt Greer; KOF 95 Special, de GSC2007; KOF 98 Easy Combo Edition, de gunloc941.

Os jogos, os nomes e as marcas são dos seus donos. Projeto de fãs, sem fins lucrativos e sem ligação com a SNK ou a SEGA.

---

<a name="english"></a>
# Neo Geo on Dreamcast (English)

**63 Neo Geo games running on the Sega Dreamcast, open source.** These are standalone GDI ports made for GDEMU.

> **No ROMs, BIOS or ready-made discs are included.** This is source code only: you supply your own files and build on your own computer. Please do not request or share ROMs, BIOS files or built discs in issues, pull requests or forks.

**Features:** 320x240 pixel-exact video, Z80 and YM2610 sound with samples streamed from disc, a setup screen for MVS or AES mode, region and buttons (saved to the VMU), a VMU logo, coin on the L trigger, and Start+A+B+X+Y held for 1 second to return to the Dreamcast menu.

**How it works:** each folder contains an engine that stands in for the Neo Geo board. At build time, the most used parts of the game's 68000 program are converted to C on your machine, and an interpreter handles the rest. That is why your own ROM is needed to build.

**Building:**
1. On Linux (or Ubuntu under WSL), install KallistiOS in `/opt/toolchains/dc`. The tested version is commit `705c862` with the `legacy` toolchain profile (GCC 13.2.0). You also need `make`, `python3` and `python3-numpy`.
2. Put the game set and `neogeo.zip` in the game's `roms/` folder. The table above lists the set names.
3. Run `bash compilar.sh` in the game's folder.
4. Copy the resulting `gdi/` folder to a numbered folder on your GDEMU card.

Files are matched by CRC-32, and `tools/arquivos.txt` lists what each game needs. The ports are made for GDEMU.

**USB-GDROM:** the GDI does not boot on some units. **[Open the converter](https://fabio14789.github.io/neogeo-dreamcast/gdi-para-cdi/gdi2cdi.html)** in your computer's browser and choose the game folder (or download [gdi2cdi.html](gdi-para-cdi/gdi2cdi.html) to use it offline): it creates a `.cdi` file on your computer, with nothing to install or upload. Command line: `python3 gdi-para-cdi/gdi2cdi.py GDI_FOLDER`. It only supports this project's individual games. Burning to CD-R is not recommended.

Forks and pull requests are welcome. The code is GPL-3.0, so if you distribute a modified version, publish its source too. This is a non-profit fan project, not affiliated with SNK or SEGA.
