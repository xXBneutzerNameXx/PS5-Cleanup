<div align="center">

<img src="bilder/1.4/banner.jpg" width="100%" alt="PS5 Cleanup – Limpe o seu PS5 sem reinstalar nem redefinir">

🇬🇧 [English](README.md) · 🇩🇪 [Deutsch](README.de.md) · 🇪🇸 [Español](README.es.md) · 🇧🇷 **Português** · 🇫🇷 [Français](README.fr.md) · 🇮🇹 [Italiano](README.it.md) · 🇸🇦 [العربية](README.ar.md) · 🇷🇺 [Русский](README.ru.md) · 🇵🇱 [Polski](README.pl.md) · 🇹🇷 [Türkçe](README.tr.md)

**Limpe o seu PS5 e deixe-o como recém-configurado, sem reinstalar nem redefinir.**

[![Versão](https://img.shields.io/github/v/release/xXBneutzerNameXx/PS5-Cleanup?style=for-the-badge&label=Vers%C3%A3o&color=2f6fdf)](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases/latest) [![Downloads](https://img.shields.io/github/downloads/xXBneutzerNameXx/PS5-Cleanup/total?style=for-the-badge&label=Downloads&color=1f7a3a)](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases) [![Firmware](https://img.shields.io/badge/Firmware-4.03%20%E2%80%93%2014.42-444444?style=for-the-badge)](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions/categories/compatibility) [![Licença](https://img.shields.io/badge/Licen%C3%A7a-GPL--3.0-6e40c9?style=for-the-badge)](LICENSE)

### [⬇️ Baixar o PS5 Cleanup 2.1](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases/latest)

<sub>Basta um arquivo: <code>ps5cleanup_v2.1.elf</code>. Opcional: o app com ícone próprio, <code>PS5Cleanup_App_2.1.zip</code>.</sub>

<sub>Roda no PS5, PS5 Slim e PS5 Pro com firmware 4.03 a 14.42; detalhes em <a href="#compatibilidade">Compatibilidade</a>.</sub>

</div>

> [!IMPORTANT]
> **A 2.1 foi melhorada em 2 de janeiro de 2027.** Se você baixou a 2.1 antes das 22:00 (horário da Alemanha), baixe-a de novo, por favor. O PS5 Cleanup não consegue oferecer o novo arquivo por conta própria, porque o número da versão continua o mesmo.
> - Apagar muitas imagens e vídeos de uma vez ficou bem mais rápido e precisa de muito menos memória.
> - Uma pasta vazia que o PS5 só libera depois de reiniciar não é mais mostrada como erro (#4365).
> - Novos apps são reconhecidos. Se dois apps compartilham uma pasta e você apaga só um deles, a pasta fica.

<div align="center">

[Visão geral](#visao-geral) · [Como usar](#como-usar) · [Comentários](#comentarios) · [Comunidade](#comunidade)

<img src="bilder/2.0/ergebnis-en.jpg" width="100%" alt="PS5 Cleanup depois da análise: o que há no PS5">

<sub><b>Depois da análise:</b> o que há no seu PS5: Jogos, Mídia e Mais. Nada foi alterado.</sub>

</div>

<details>
<summary><b>📸 Mais capturas</b> (selecionar, ícone aberto, backup e restauração; clique para abrir)</summary>
<br>

<table>
<tr>
<td width="33%"><img src="bilder/2.0/kacheln-en.jpg" alt="PS5 Cleanup 2.0 – Selecionar"></td>
<td width="33%"><img src="bilder/2.0/geoeffnet-en.jpg" alt="PS5 Cleanup 2.0 – Ícone aberto"></td>
<td width="33%"><img src="bilder/2.0/backup-en.jpg" alt="PS5 Cleanup 2.0 – Backup e restauração"></td>
</tr>
<tr>
<td><b>Selecionar:</b> cada jogo e cada app é um ícone com imagem, nome e tamanho. Nada vem marcado de antemão.</td>
<td><b>Ícone aberto:</b> tudo o que pertence a ele em uma página. À esquerda: o que será excluído e o que acontece depois.</td>
<td><b>Backup e restauração:</b> faça backup de jogos salvos, troféus, imagens, vídeos e apps e restaure exatamente o que quiser.</td>
</tr>
</table>

<sub>As capturas mostram o app em inglês. O app funciona em inglês, alemão, espanhol, português, francês, italiano, árabe, russo, polonês e turco; o idioma é trocado na tela inicial.</sub>

</details>

> [!WARNING]
> **Nunca escolha “Recriar banco de dados”:** a Sony exclui com isso os jogos que você mesmo instalou a partir de arquivos PKG (PS4 e PS5).
>
> <details>
> <summary><b>Leia antes de começar</b></summary>
>
> **Melhor resultado:** reinicie o PS5, carregue o seu jailbreak e inicie o PS5 Cleanup. O PS5 Cleanup fecha sozinho os programas em execução antes de excluir.
>
> **Backup e restauração:** mantenha uma segunda cópia dos jogos salvos importantes (o backup da própria Sony ou a nuvem do PS Plus) e não confie só neste backup.
>
> **Menu de reparo da Sony:** com o PS5 Cleanup você não precisa de “Recriar banco de dados”. Também nunca escolha “Redefinir PS5” nem “Redefinir PS5 (Reinstalar software do sistema)”.
>
> </details>

## O que é?

O **PS5 Cleanup** deixa um PS5 desbloqueado como recém-configurado, sem reinstalar nem redefinir o software do sistema. Ele roda **direto no PS5** (`ps5cleanup_v2.1.elf`, com ícone próprio na tela inicial; opcionalmente como app, sem PC e sem Homebrew Launcher, com o DualSense na sua TV, ou num navegador no celular ou no PC), mostra tudo com nomes legíveis e exclui só o que você seleciona: jogos avulsos, dados salvos e troféus, ou tudo de uma vez. Disponível em **inglês, alemão, espanhol, português, francês, italiano, árabe, russo, polonês e turco** (inicia no idioma do sistema do seu PS5 se for um deles, senão em inglês; Quadrado na tela inicial troca o idioma). Duas formas de limpar: **Escolher eu mesmo** (marcar entradas avulsas) ou **Limpar tudo** (tudo o que está no SSD interno de uma vez; o M.2 é você quem inclui, e o armazenamento estendido e os pendrives ficam sempre intocados). O software do sistema, o emparelhamento da unidade de disco, a conta e as licenças reais nunca são tocados, e a área Jailbreak sempre fica. Ao iniciar, o **modo de teste** está ativado: você pode ver tudo, nada é excluído.

<a name="visao-geral"></a>
## Visão geral

| 🧹 Limpo | 🛡️ Seguro | 🎮 Na TV ou no navegador |
|---|---|---|
| Ícones, apps e jogos são removidos pela própria Sony: sem ícones vazios, sem reconstruir o banco de dados | O software do sistema, as contas e as licenças legítimas nunca são tocados. Os jogos só são excluídos se você os selecionar ou usar “Limpar tudo”. Nada é excluído até você confirmar | Ícone próprio na tela inicial, controlado com o controle, ou num navegador no celular ou no PC. O ELF não precisa de FTP nem de pendrive |
| **📦 Um ícone por jogo e app** | **🧪 Modo de teste** | **📱 Comentários direto do app** |
| Ao abrir, você vê tudo o que pertence a ele; só é atribuído com provas, nada é adivinhado | O app inicia no modo de teste: mostra tudo como numa exclusão real e não exclui nada até você desativá-lo | Enviados direto pelo PS5 com internet; senão por código QR no celular. Sem conta, sem senhas |

<details>
<summary><b>📋 Todas as funções em detalhe</b> (clique para abrir)</summary>

<br>

**🎮 Controle**

- Ícone próprio na tela inicial, controlado com o DualSense na TV, sem PC e sem Homebrew Launcher
- Controle pelo navegador no celular ou no PC, na rede doméstica, sem login: o mesmo app; para excluir, em vez de segurar ✕ você marca "Conferi o que será excluído" e clica em "Excluir agora"
- Visão geral num relance: modelo, firmware, pontos de entrada do jailbreak configurados, emparelhamento da unidade de disco e espaço livre
- Tamanho de cada entrada direto na lista (calculado em segundo plano)
- Opcionalmente como app com ícone próprio em Mídia (com o ShadowMount+): basta tocar no ícone; o app traz o ELF dentro e o inicia sozinho, e sempre há um só ícone
- Desinstalar no app (Opções) remove o PS5 Cleanup com o ícone, o app e os registros do console; os registros do pendrive ficam
- Inglês, alemão, espanhol, português, francês, italiano, árabe, russo, polonês e turco: o PS5 Cleanup inicia no idioma do sistema do seu PS5 se for um deles, senão em inglês; Quadrado na tela inicial troca o idioma
- Registro a qualquer momento em Opções ("Salvar registro"); além disso, o PS5 Cleanup o salva sozinho como arquivo: com pendrive, logo ao iniciar; senão, no mais tardar antes de excluir, no armazenamento interno ou no M.2
- Como fonte própria no Payload Manager: Settings → Manage Sources → Add Source e depois `https://raw.githubusercontent.com/xXBneutzerNameXx/PS5-Cleanup/main/payloads.json`; as versões novas chegam sozinhas (ideia e modelo: Strongt1me)

**🧹 Exclusão limpa**

- Uma passada basta: antes de excluir, os programas carregados em segundo plano são fechados; o jailbreak, o nanoDNS, o Payload Manager e os servidores FTP continuam rodando, a não ser que justamente eles estejam selecionados para exclusão
- Os ícones são removidos de forma limpa pelo próprio serviço de desinstalação da Sony, as fotos e os vídeos pelo serviço de exclusão da Sony, os dados salvos junto com a entrada na lista de dados salvos da Sony
- Cada jogo e arquivo no M.2 aparece separadamente: as pastas em si ficam, e o M.2 tem uma confirmação própria
- Jogos do ShadowMount: só o ícone ou o jogo com o ícone; antes, o ShadowMount+ é parado de forma limpa
- Playden: jogos da Steam, GOG, Epic e EA e os importados podem ser removidos um a um: arquivos do jogo, ícone e entrada na lista de jogos do Playden numa passada só, e o Playden continua instalado. Jogos que só ficaram na lista do Playden são removidos dela. Os dados salvos deles aparecem com imagem e nome em Dados salvos, também os de jogos que já não existem. Os dados do próprio Playden ficam marcados em vermelho. Se o Playden estiver aberto, o PS5 Cleanup o fecha antes
- No final: tela de resultado com cada entrada; se tudo foi excluído: ✕ Reiniciar (recomendado) ou ○ Sair; se sobrar algo, o motivo aparece logo abaixo: ✕ Tentar novamente, △ Relatar um problema ou ○ Sair

**🔎 Reconhecer e atribuir**

- Um bloco por app e por jogo (o ícone no topo, embaixo tudo o que pertence a ele; só é atribuído com provas: ID, nome ou o próprio programa do app)
- Nomes legíveis e imagens em três abas: Jogos (PS5, PS4 e ISO de PS3) com as atualizações e cada DLC selecionáveis separadamente, Mídia (apps e programas) e Mais (jogos salvos, troféus, outros, jailbreak)
- Apps homebrew desconhecidos: as pastas deles são encontradas a partir dos arquivos de programa; o que é apenas suposto nunca é marcado automaticamente
- Pastas de coleção como games, saves, roms ou backups dentro da pasta de dados de um programa são divididas sempre que estiver claro o que pertence a quê: cada jogo, jogo salvo ou backup vira uma entrada própria

**🛡️ Segurança**

- Proteção do jailbreak: YouTube (Y2JB), Netflix ('N Hack), jogos Lua, jailbreak por jogo salvo de PS2, jailbreak por Ren'Py (yarpe), PS5 LiteJB e um jailbreak WebKit salvo offline são detectados e nunca marcados automaticamente; ao marcá-los ou excluí-los aparece um aviso claro
- Analisar e marcar não exclui nada; nada é excluído até você confirmar (Escolher eu mesmo: segurar ✕ por 2 segundos; Limpar tudo: digitar `EXCLUIR`)
- Modo de teste ao iniciar: ver tudo, não excluir nada; é desativado em Opções. O backup funciona também no modo de teste, restaurar só depois de desativá-lo

</details>

## Requisitos

- PS5 desbloqueado com um carregador de payloads ou o Payload Manager
- Para o ELF: não precisa de PC, FTP nem pendrive
- Para o controle pelo navegador: um celular ou PC na mesma rede doméstica que o PS5
- Só para o app (opcional): o ShadowMount+ e copiar uma vez a pasta do app para o PS5 por FTP ou com um gerenciador de arquivos

<a name="como-usar"></a>
## Como usar

1. **Iniciar, de duas formas:**
   - **ELF:** carregue o seu jailbreak e inicie o `ps5cleanup_v2.1.elf` das [releases](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases/latest) com o seu carregador de payloads ou com o Payload Manager.
   - **App (opcional):** copie a pasta `PSCL00001` de `PS5Cleanup_App_2.1.zip` para `/data/homebrew/` no seu PS5. O ShadowMount+ adiciona o ícone em Mídia; depois basta tocar no ícone. Para atualizar, carregue uma vez o ELF mais novo da pasta principal de um pendrive ou pelo Payload Manager e o app se atualiza sozinho.

   O registro vai para um pendrive conectado, senão para o PS5 (pasta `/data/PS5-Cleanup-Logs`). Para usar o celular ou o PC, abra num navegador o endereço que aparece embaixo na tela inicial.
2. ✕ = *Analisar*; depois confira com calma o que foi encontrado. O app está no **modo de teste** e não exclui nada. Se a lista estiver certa, desative o modo de teste em Opções.
3. ✕ = *Escolher eu mesmo*: abra um ícone com ✕ e marque o que deve sair, □ = Continuar para excluir, na tela de confirmação segure ✕ por 2 segundos; ou △ = *Limpar tudo*: se quiser, inclua o M.2 com ✕, digite `EXCLUIR` e △ = Limpar.
4. No final a tela de resultado mostra cada entrada. Se tudo foi excluído: ✕ *Reiniciar* (recomendado) ou ○ *Sair*. Se sobrar algo, o motivo aparece embaixo: ✕ *Tentar novamente* (analisa de novo e marca o que sobrou), △ *Relatar um problema* ou ○ *Sair*. Antes de sair ou reiniciar vem o comentário opcional. Em seguida, inicie o seu jailbreak como sempre.

**Mais fácil com o Payload Manager:** o PS5 Cleanup está disponível lá como fonte própria, sem precisar baixar o ELF e copiá-lo você mesmo. No Payload Manager vá em Settings → Manage Sources → Add Source e digite este endereço:  
`https://raw.githubusercontent.com/xXBneutzerNameXx/PS5-Cleanup/main/payloads.json`  
O PS5 Cleanup aparece então na lista com o ícone e pode ser iniciado na hora. Versões novas são oferecidas automaticamente na próxima vez que as fontes forem atualizadas. Se aparecer "URL unreachable", falta a resolução de nomes no PS5, normalmente porque o nanoDNS não está rodando.

**Sobre o app:** copie-o por FTP ou com um gerenciador de arquivos. O app traz o ELF dentro e o inicia sozinho pelo carregador de ELF do jailbreak (porta 9021). Se o carregador não responder, o ícone mostra "PS5 Cleanup não iniciado"; então carregue você mesmo o ELF como sempre e o app continua sozinho. Se o console mostrar "CE-107750-0" ao tocar no ícone, falta a permissão de início: no seu programa de FTP, defina como 777 as permissões da pasta `PSCL00001` e de todo o conteúdo dela, ou carregue o ELF uma vez, que ele define as permissões sozinho.

> [!WARNING]
> **Nada de "Recriar banco de dados":** "Recriar banco de dados" da Sony (modo de segurança) exclui os **jogos que você mesmo instalou a partir de arquivos PKG (PS4 e PS5)**; depois é preciso instalá-los de novo. Com o PS5 Cleanup a reconstrução não é necessária. **Nunca** escolha "Redefinir PS5" nem "Redefinir PS5 (Reinstalar software do sistema)".
>
> **Melhor resultado:** reinicie o PS5, carregue o seu jailbreak e inicie o PS5 Cleanup. O PS5 Cleanup fecha sozinho os programas em execução antes de excluir. Se o ShadowMount não parar a tempo, tudo o que diz respeito ao ShadowMount fica intocado por segurança. Não é um erro: reinicie e exclua de novo.

Guia completo: [LEIAME.txt](docs/LEIAME.txt)

<details>
<summary><b>✨ Novidades na 2.1: só correções</b> (clique para abrir)</summary>

<br>

- **Troféus de PS4:** backup, exclusão e restauração agora funcionam também quando os contadores do PS5 não batem com a própria lista dele. O que você marca volta, mesmo que o PS5 já tenha troféus desse jogo. Funciona em qualquer ordem, também misturados com troféus de PS5 e depois de excluir todos. O resumo dos seus troféus de PS4 não aparece mais como item próprio na lista: o PS5 Cleanup o mantém correto ao excluir e restaurar. Se ele já estiver danificado, o PS5 Cleanup pergunta depois da verificação se deve repará-lo. Os troféus em si não são alterados.
- **Alguns ícones e apps ficavam** se o PS5 respondesse devagar uma vez, se o banco de dados da Sony citasse o jogo em mais um lugar ou se a pasta do app já não existisse. Agora eles saem.
- **Jogos pelo ps4mount:** o PS5 Cleanup agora espera tempo suficiente até o ps4mount fechar. Com o PS5 Cleanup aberto como app, nunca dava para fechar o ps4mount, e os jogos ficavam. Agora funciona.
- **Playden:** Jogos da GOG, Epic e EA, assim como os importados, agora podem ser excluídos da mesma forma que os da Steam. Se o Playden não responder na hora, o PS5 Cleanup pergunta de novo em vez de desistir.
- **Menos coisas ficam para trás:** Se um único arquivo não puder ser excluído, só ele e as pastas em que está permanecem. Todo o resto é excluído. Se você marcou jogos no armazenamento expandido, no SSD M.2 ou no USB, eles agora também são excluídos mesmo quando outro programa tem jogos montados. “Limpar tudo” continua sem tocar no SSD M.2, a menos que você o inclua expressamente. Os programas em segundo plano têm mais tempo para fechar.
- **Unidades USB grandes:** pastas com muitos milhares de arquivos são verificadas mais rápido. Mesmo com um backup grande na unidade, os tamanhos agora são calculados em segundos, não em minutos.
- **Nomes corretos:** os jogos salvos e os restos de jogos excluídos agora têm o mesmo nome que na sua biblioteca e não mais, por exemplo, “RebelSettings”.

[Todas as mudanças da 2.1](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases/tag/v2.1)

</details>

<details>
<summary><b>✨ Novidades na 2.0: firmware 14.00 a 14.42, ícones com imagem, 4K com o chip gráfico</b> (clique para abrir)</summary>

<br>

- **Firmware 14.00 a 14.42:** o PS5 Cleanup agora também analisa, exclui, faz backup e restaura nessas versões – como ELF, como app e no navegador. É preciso o kstuff; para o app, também o ShadowMount+.
- **Ícones em vez de uma lista longa:** tudo fica em três abas – Jogos, Mídia e Mais. Cada ícone mostra imagem, nome e tamanho. Ao abrir, você vê em uma página o que pertence a ele: o jogo com atualizações e complementos, arquivos de instalação, dados, imagens e vídeos. Jogos salvos e troféus têm ícones próprios em Mais.
- **Fluido e nítido em 4K:** o app agora desenha com o chip gráfico do PS5. Ao fundo aparece a imagem do jogo que você selecionou.
- **Imagens e vídeos um a um:** você pode ver cada captura com miniatura e escolher individualmente, separadas em capturas próprias e capturas de troféus – também as capturas em HDR.
- **Backups em um relance:** se o PS5 Cleanup estiver instalado como app, o ícone dele mostra de qual console e de qual conta é cada backup, quando foi feito e o tamanho. ✕ leva direto à restauração.
- **Restaurar ficou mais fácil:** você não precisa mais iniciar um jogo nem ganhar um troféu para os jogos salvos e troféus voltarem. O que falta, o PS5 Cleanup cria sozinho. Só a conta precisa continuar no PS5.
- **Jogos abertos:** se você quiser excluir ou restaurar jogos salvos ou troféus de um jogo que ainda está aberto, o PS5 Cleanup avisa antes e fecha o jogo sozinho.

[Todas as mudanças da 2.0](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases/tag/v2.0)

</details>

Versões anteriores: [todas as releases](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases)

<a name="compatibilidade"></a>
## Compatibilidade

A versão 2.1 foi testada em dois PS5 Pro (CFI-7121) com firmware 13.60 e 14.42; a 2.0, também com 12.00 e 14.23. Segundo os comentários recebidos, o PS5 Cleanup funciona a partir do firmware 4.03. No firmware 14.xx é preciso o kstuff; para o app, também o ShadowMount+. Firmware acima de 14.42 ainda não foi testado: nele o PS5 Cleanup só analisa e faz backup – excluir, restaurar e desinstalar chegarão com uma atualização. Você pode informar o seu console e o seu firmware em [Compatibility](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions/categories/compatibility).

## Solução de problemas

| O que acontece | O que ajuda |
|---|---|
| O ícone mostra "PS5 Cleanup não iniciado" | O carregador de ELF do jailbreak (porta 9021) não responde. Carregue o jailbreak de novo ou carregue você mesmo o `ps5cleanup_v2.1.elf`; o app se conecta sozinho. |
| O Payload Manager diz "URL unreachable" | Falta a resolução de nomes no PS5, normalmente porque o nanoDNS não está rodando. |
| Uma entrada fica porque está "em uso" | Um jogo ou programa ainda está usando os dados, muitas vezes um jogo suspenso. Reinicie o PS5 e exclua a entrada de novo. |
| Jogos do Playden não podem ser excluídos | O Playden está preparando um jogo nesse momento. Deixe terminar e exclua de novo. |
| A página do navegador não abre | O endereço aparece no canto inferior direito da tela inicial do PS5 Cleanup (normalmente porta 9100, senão a próxima livre até 9109). O celular ou o PC precisa estar na mesma rede doméstica. |
| Algumas entradas ficam "por segurança porque o ShadowMount ainda estava ativo" | O ShadowMount não parou a tempo: não é um erro. Reinicie o PS5, não carregue o ShadowMount (nem o Kraken Mount) e exclua de novo. |
| Fotos ou vídeos ficam e a tela de resultado diz que não é um erro | A Sony só exclui fotos e vídeos enquanto o PS5 Cleanup está aberto na TV – não quando ele só roda em segundo plano (controle pelo navegador). Abra o PS5 Cleanup pelo ícone dele e exclua de novo. |
| Um jogo salvo fica porque o jogo dele ainda está aberto | Feche o jogo por completo (também em segundo plano) e exclua de novo. |
| Outra coisa não funcionou | No final, envie um comentário com "Não, algo não funcionou"; o registro me mostra o que aconteceu. Ou abra um [issue](https://github.com/xXBneutzerNameXx/PS5-Cleanup/issues). |

## O que o programa não toca

Software do sistema, emparelhamento da unidade de disco, conta de usuário, ativação, licenças reais, apps do sistema da Sony e configurações do sistema. Nada é instalado nem redefinido. O app para o PS5 só altera os bancos de dados da Sony de forma pontual: as entradas de dados salvos excluídos, informações de complementos danificadas de um jogo que você exclui, ícones que uma ferramenta colocou diretamente na lista de apps da Sony e que você escolhe excluir, e as entradas de jogos cujos arquivos foram excluídos sem passar pela Sony. Cada uma dessas alterações é verificada antes e feita por completo ou não é feita.

## Privacidade

O PS5 Cleanup não guarda nada no PS5 além do próprio ícone (e do app, se você o copiar), dos **registros** (pendrive, senão no PS5), de uma lista no pendrive com os arquivos de programa já lidos (para que a próxima análise seja mais rápida) e do seu backup, se você fizer um. Nada de configurações. "Desinstalar" no app (só com o ELF, "Remover" no final da exclusão) remove isso do console; os registros, essa lista e o backup no pendrive ficam, assim como um backup no M.2.

<details>
<summary><b>O que passa pela rede</b> (clique para abrir)</summary>

<br>

- **Aviso de atualização:** ao iniciar, o PS5 Cleanup pergunta uma vez ao GitHub (`api.github.com`) qual é a versão mais recente. Só essa consulta é enviada; como ao abrir qualquer site, o GitHub vê o endereço de internet. Sem internet nada acontece.
- **Obter atualização:** só se você escolher em Opções. Então o PS5 Cleanup baixa a versão nova do GitHub e verifica o tamanho, a soma de verificação e se é mesmo o PS5 Cleanup antes de salvá-la. Ela não é executada automaticamente; se algo der errado, a versão antiga fica sem alterações.
- **Controle pelo navegador:** a página vem do próprio PS5 e só responde a dispositivos da rede doméstica. Nada vai para a internet; no navegador não fica nada além das imagens dos ícones no cache (no máximo 10 minutos). Quando o PS5 Cleanup fecha, a página também some.
- **Tela inicial e lista de nomes:** ao iniciar e ao trocar o idioma, o PS5 Cleanup busca no servidor de comentários (`feedback.ps5cleanup.workers.dev`) os avisos da tela inicial e a lista atual de nomes de homebrews. Só são enviados a consulta, os dados de versão e o código do idioma; como ao abrir qualquer site, o servidor vê o endereço de internet. Sem internet nada acontece.
- **Comentários:** veja [Comentários](#comentarios); nada sai sem o seu "Enviar".

</details>

<a name="comentarios"></a>
## Comentários

**Direto do app:** no final (antes de "Reiniciar" ou "Sair") e em Opções, em "Enviar comentários", o PS5 Cleanup pergunta rapidamente se tudo funcionou. É opcional, "Sem comentários" sempre funciona. Com internet o PS5 envia direto; sem internet ele mostra um código QR para o celular. Sem conta, sem PC.

<details>
<summary><b>O que o comentário contém</b> (clique para abrir)</summary>

<br>

Ele contém versão, edição (app, ELF ou navegador), idioma do sistema (só o código), carimbo de compilação, número do modelo, firmware, emparelhamento da unidade de disco, pontos de entrada do jailbreak configurados, armazenamento conectado, ShadowMount, números por área, nos erros códigos de erro curtos (passo, tipo de entrada, local, código), a sua resposta e, se quiser, uma nota curta. **Nunca é incluído: contas, senhas, endereços IP e MAC, número de série.** O principal aparece à direita da tela em "ISTO SERÁ ENVIADO"; nada sai até você escolher "Enviar".

**Com internet** o PS5 também envia o **registro limpo** (sem endereços IP, de e-mail e MAC, números de série, ID de usuário e o ID do console no nome da pasta de backup) e os nomes dos programas carregados que estão rodando (só os nomes, sem caminhos). O registro contém nomes de jogos e apps e caminhos de pastas do seu console, para que um erro possa ser rastreado. **Sem internet** o código QR só contém os dados e os números, sem registro; nada é guardado até você tocar em "Enviar" no celular. Como em qualquer visita a um site, o servidor vê rapidamente o endereço de internet; ele não é guardado. A página roda na Cloudflare em `feedback.ps5cleanup.workers.dev` ([aviso de privacidade](https://feedback.ps5cleanup.workers.dev/datenschutz?l=en), em inglês). Se você pedir, o seu comentário é excluído: abra um issue no [GitHub](https://github.com/xXBneutzerNameXx/PS5-Cleanup/issues) e informe o número dele, mostrado depois do envio (ou, aproximadamente, o horário e o modelo).

</details>

Mais detalhes: em [issues](https://github.com/xXBneutzerNameXx/PS5-Cleanup/issues) ou em [Discussions](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions) (modelo, firmware e resultado em [Compatibility](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions/categories/compatibility)), de preferência com o **registro**. Isso também funciona sem excluir nada: em Opções, "Salvar registro" o salva no pendrive, também no modo de teste.

<a name="comunidade"></a>
### 🗳️ Comunidade do PS5 Cleanup: a sua opinião conta!

**Qual PS5 você tem?** Me ajude a melhorar o PS5 Cleanup para os diferentes modelos de console e versões de firmware!

[**🗳️ Vote na enquete**](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions/4) · [**💬 Participe das discussões**](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions) · [**🎮 Informe a compatibilidade**](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions/categories/compatibility)

## Licença e agradecimentos

O app para o PS5 (`2.1/`, `ps5cleanup_v2.1.elf`, `PS5Cleanup_App_2.1.zip`) está sob GPL-3.0-or-later (c) 2026 da_Chris86; o código da antiga versão para Windows está sob MIT. Texto da licença: [LICENSE](LICENSE); componentes de terceiros: [HINWEISE_LIZENZEN.txt](docs/HINWEISE_LIZENZEN.txt) (em alemão e inglês).

O PS5 Cleanup é gratuito. Você sempre o recebe de graça em https://github.com/xXBneutzerNameXx/PS5-Cleanup – se pagou por ele em algum lugar, não precisava. Versões modificadas ou compiladas por outros não podem ser apresentadas como versões de da_Chris86 ([LIZENZ_ZUSATZ.txt](docs/LIZENZ_ZUSATZ.txt)).

Obrigado a [drakmor](https://github.com/drakmor) (ftpsrv, ps5-hwinfo), [earthonion](https://github.com/earthonion) (ddd_status), [BlackBearRevived](https://github.com/BlackBearRevived) (ps5-opengl), [OpenGNM](https://github.com/PS4-OpenGNM), John Törnblom (ps5-payload-sdk, ftpsrv), [seregonwar](https://github.com/seregonwar) (zftpd), aos autores do ShadowMountPlus e do PS5Upload e ao [Project Nayuki](https://www.nayuki.io/page/qr-code-generator-library) (biblioteca de código QR).

Obrigado a todos que ajudam com registros e comentários, e a todos que confiam no PS5 Cleanup.

Desenvolvido por da_Chris86 com Claude (Anthropic). Revisão de código independente: Claude Code. Ideia, requisitos e testes no console real: da_Chris86.

**Uso por sua conta e risco: o que é excluído some para sempre.** Faça antes uma cópia dos jogos salvos, fotos, vídeos e de tudo o que for importante para você. Projeto comunitário não oficial, sem vínculo com a Sony. PlayStation e PS5 são marcas registradas da Sony Interactive Entertainment Inc.
