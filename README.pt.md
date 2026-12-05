<div align="center">

<img src="bilder/1.4/banner.jpg" width="100%" alt="PS5 Cleanup – Limpe o seu PS5 sem reinstalar nem redefinir">

🇬🇧 [English](README.md) · 🇩🇪 [Deutsch](README.de.md) · 🇪🇸 [Español](README.es.md) · 🇧🇷 **Português**

**Limpe o seu PS5 como recém-configurado, sem reinstalar e sem redefinir.**

[![Versão](https://img.shields.io/github/v/release/xXBneutzerNameXx/PS5-Cleanup?style=for-the-badge&label=Vers%C3%A3o&color=2f6fdf)](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases/latest) [![Downloads](https://img.shields.io/github/downloads/xXBneutzerNameXx/PS5-Cleanup/total?style=for-the-badge&label=Downloads&color=1f7a3a)](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases) [![Firmware](https://img.shields.io/badge/Firmware-4.03%20%E2%80%93%2013.60-444444?style=for-the-badge)](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions/categories/compatibility) [![Licença](https://img.shields.io/badge/Licen%C3%A7a-GPL--3.0-6e40c9?style=for-the-badge)](LICENSE)

### [⬇️ Baixar o PS5 Cleanup 1.5](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases/latest)

<sub>Um arquivo basta: <code>ps5cleanup_v1.5.elf</code>. Opcional: o app com ícone próprio, <code>PS5Cleanup_App_1.5.zip</code>.</sub>

<sub>Roda no PS5, PS5 Slim e PS5 Pro com firmware 4.03 a 13.60; detalhes em <a href="#compatibilidade">Compatibilidade</a>.</sub>

</div>

<div align="center">

[Visão geral](#visao-geral) · [Como usar](#como-usar) · [Comentários](#comentarios) · [Comunidade](#comunidade)

<img src="bilder/1.4/ergebnis-en.jpg" width="100%" alt="PS5 Cleanup depois da análise: o que há no PS5">

<sub><b>Depois da análise:</b> o que há no seu PS5, por áreas: jogos, apps, dados salvos, troféus, fotos e vídeos. Nada foi alterado.</sub>

</div>

<details>
<summary><b>📸 Mais capturas</b> (selecionar, limpar tudo, pronto; clique para abrir)</summary>
<br>

<table>
<tr>
<td width="33%"><img src="bilder/1.1/auswahl-en.jpg" alt="Selecionar entradas no PS5 Cleanup"></td>
<td width="33%"><img src="bilder/1.1/alles-bereinigen-en.jpg" alt="Limpar tudo: o que é liberado em cada unidade"></td>
<td width="33%"><img src="bilder/1.1/fertig-en.jpg" alt="Tela final com comentários"></td>
</tr>
<tr>
<td><b>Selecionar:</b> cada entrada com o ícone, a unidade e o tamanho. À direita: o que será excluído e o que acontece depois. Nada vem marcado de antemão.</td>
<td><b>Limpar tudo:</b> o que é liberado em cada unidade, com um aviso claro quando os jogos no M.2 também são excluídos. Nada é excluído até você digitar EXCLUIR.</td>
<td><b>Pronto:</b> o que foi excluído, o registro no pendrive e os comentários por código QR.</td>
</tr>
</table>

<sub>As capturas mostram o app em inglês. O app funciona em inglês, alemão, espanhol e português; o idioma é trocado na tela inicial.</sub>

</details>

## O que é?

O **PS5 Cleanup** deixa um PS5 desbloqueado como recém-configurado, sem reinstalar nem redefinir o software do sistema. Ele roda **direto no PS5** (`ps5cleanup_v1.5.elf`, com ícone próprio na tela inicial; opcionalmente como app, sem PC e sem Homebrew Launcher, com o DualSense na sua TV, ou num navegador no celular ou no PC), mostra tudo com nomes legíveis e exclui só o que você seleciona: jogos avulsos, dados salvos e troféus, ou tudo de uma vez. Disponível em **inglês, alemão, espanhol e português** (inicia no idioma do sistema do seu PS5 se for um deles, senão em inglês; Quadrado na tela inicial troca o idioma).

<a name="visao-geral"></a>
## Visão geral

| 🧹 Limpo | 🛡️ Seguro | 🎮 Na TV ou no navegador |
|---|---|---|
| Ícones, apps e jogos são removidos pela própria Sony: sem ícones vazios, sem reconstruir o banco de dados | Os pontos de entrada do jailbreak e os jogos de PS4 ficam protegidos. Nada é excluído até você confirmar | Ícone próprio na tela inicial, controlado com o controle, ou num navegador no celular ou no PC. O ELF não precisa de FTP nem de pendrive |
| **📦 Um bloco por app** | **🧪 Modo de teste** | **📱 Comentários direto do app** |
| O ícone no topo e embaixo tudo o que pertence a ele; só é atribuído com provas, nada é adivinhado | O app inicia no modo de teste: mostra tudo como numa exclusão real e não exclui nada até você desativá-lo | Enviados direto pelo PS5 com internet; senão por código QR no celular. Sem conta, sem senhas |

<details>
<summary><b>📋 Todas as funções em detalhe</b> (clique para abrir)</summary>

<br>

**🎮 Controle**

- Com o DualSense na TV ou num navegador no celular ou no PC (rede doméstica, sem login)
- Painel com modelo, firmware, pontos de entrada do jailbreak, emparelhamento da unidade de disco e espaço livre
- Tamanho de cada entrada na lista
- Opcionalmente como app com ícone próprio em Mídia (com o ShadowMount+): basta tocar no ícone; o app traz o ELF dentro e o inicia sozinho, e sempre há um só ícone
- Desinstalar no app (Opções) remove o PS5 Cleanup com o ícone, o app e os registros do console; os registros do pendrive ficam
- Inglês, alemão, espanhol e português: Quadrado na tela inicial troca o idioma
- Registro a qualquer momento em Opções ("Salvar registro"); ao excluir, ele também é salvo sozinho como arquivo. O registro fica em inglês
- Como fonte própria no Payload Manager: Settings → Manage Sources → Add Source e depois `https://raw.githubusercontent.com/xXBneutzerNameXx/PS5-Cleanup/main/payloads.json`; as versões novas chegam sozinhas (ideia e modelo: Strongt1me)

**🧹 Exclusão limpa**

- Uma passada basta: antes de excluir, os programas carregados em segundo plano são fechados; o jailbreak, o nanoDNS, o Payload Manager e os servidores FTP continuam rodando, a não ser que justamente eles estejam selecionados
- Os ícones são removidos pelo serviço de desinstalação da Sony, as fotos e os vídeos pelo serviço de exclusão da Sony, os dados salvos junto com a entrada na lista de dados salvos
- Cada jogo e arquivo no M.2 aparece separadamente (as pastas ficam)
- Jogos do ShadowMount: só o ícone ou o jogo com o ícone; antes, o ShadowMount+ é parado de forma limpa
- Playden: jogos da Steam podem ser removidos um a um: arquivos do jogo, ícone e entrada na lista de jogos do Playden numa passada só, e o Playden continua instalado. Jogos que só ficaram na lista do Playden são removidos dela. Os dados salvos deles aparecem com imagem e nome em Dados salvos, também os de jogos que já não existem. Os dados do próprio Playden ficam marcados em vermelho. Para isso o Playden precisa estar fechado
- No final: tela de resultado com cada entrada; se sobrar algo, o motivo aparece logo abaixo. Depois reiniciar (recomendado) ou sair

**🔎 Reconhecer e atribuir**

- Um bloco por app e por jogo (o ícone no topo, embaixo tudo o que pertence a ele; só é atribuído com provas: ID, nome ou o próprio programa do app)
- Nomes legíveis e imagens dos ícones em 7 áreas; jogos (PS5, PS4 e ISO de PS3) com a atualização e cada DLC separados
- Apps homebrew desconhecidos: as pastas deles são encontradas a partir dos arquivos de programa; o que é apenas suposto nunca é marcado automaticamente

**🛡️ Segurança**

- Detecção e proteção do jailbreak (YouTube/Y2JB, Netflix 'N Hack, jogos Lua, jailbreak por jogo salvo de PS2, jailbreak WebKit offline)
- Analisar e marcar não exclui nada; nada é excluído até você confirmar (Escolher eu mesmo: segurar ✕ por 2 segundos; Limpar tudo: digitar `EXCLUIR`)
- Modo de teste ao iniciar: ver tudo, não excluir nada; é desativado em Opções

</details>

## Requisitos

- PS5 desbloqueado com um carregador de payloads ou o Payload Manager
- Para o ELF: não precisa de PC, FTP nem pendrive
- Para o controle pelo navegador: um celular ou PC na mesma rede doméstica que o PS5
- Só para o app (opcional): o ShadowMount+ e copiar uma vez a pasta do app para o PS5 por FTP ou com um gerenciador de arquivos

<a name="como-usar"></a>
## Como usar

1. **Iniciar, de duas formas:**
   - **ELF:** carregue o seu jailbreak e inicie o `ps5cleanup_v1.5.elf` das [releases](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases/latest) com o seu carregador de payloads ou com o Payload Manager.
   - **App (opcional):** copie a pasta `PSCL00001` de `PS5Cleanup_App_1.5.zip` para `/data/homebrew/` no seu PS5. O ShadowMount+ adiciona o ícone em Mídia; depois basta tocar no ícone. Para atualizar, carregue uma vez o ELF mais novo e o app se atualiza sozinho.

   O registro vai para um pendrive conectado, senão para o PS5 (pasta `/data/PS5-Cleanup-Logs`). Para usar o celular ou o PC, abra num navegador o endereço que aparece embaixo na tela inicial.
2. *Analisar* e conferir o que foi encontrado. O app está no **modo de teste** e não exclui nada. Se a lista estiver certa, desative o modo de teste em Opções.
3. ✕ = *Escolher eu mesmo*: marque entradas, □ = Continuar para excluir, segure ✕ por 2 segundos para confirmar; ou △ = *Limpar tudo*: escolha as unidades e digite `EXCLUIR`.
4. No final a tela de resultado mostra cada entrada e, se sobrar algo, o motivo. Depois ✕ *Reiniciar* (recomendado) ou ○ *Sair*; antes vem o comentário opcional. Depois inicie o seu jailbreak como sempre.

**Mais fácil com o Payload Manager:** o PS5 Cleanup está disponível lá como fonte própria, sem precisar baixar o ELF e copiá-lo você mesmo. No Payload Manager vá em Settings → Manage Sources → Add Source e digite este endereço:  
`https://raw.githubusercontent.com/xXBneutzerNameXx/PS5-Cleanup/main/payloads.json`  
O PS5 Cleanup aparece então na lista com o ícone e pode ser iniciado na hora. Versões novas são oferecidas sozinhas na próxima vez que as fontes forem atualizadas. Se aparecer "URL unreachable", falta a resolução de nomes no PS5, normalmente porque o nanoDNS não está rodando.

**Sobre o app:** copie-o por FTP ou com um gerenciador de arquivos. O app traz o ELF dentro e o inicia sozinho pelo carregador de ELF do jailbreak (porta 9021). Se o carregador não responder, o ícone mostra "PS5 Cleanup não iniciado"; então carregue você mesmo o ELF como sempre e o app continua sozinho.

> [!WARNING]
> **Nada de "Recriar banco de dados":** "Recriar banco de dados" da Sony (modo de segurança) exclui os **jogos de PS4 instalados a partir de PKGs falsos**; depois é preciso instalá-los de novo. Com o PS5 Cleanup a reconstrução não é necessária. **Nunca** escolha "Redefinir PS5" nem "Redefinir PS5 (Reinstalar software do sistema)".

Guia completo: [LEIAME.txt](docs/LEIAME.txt)

<details>
<summary><b>✨ Novidades na 1.5: espanhol e português, atualizar sem copiar, correções a partir dos comentários</b> (clique para abrir)</summary>

<br>

- **Novo: espanhol e português** no ELF, no app e no controle pelo navegador. Ele inicia no idioma do sistema do seu PS5; Quadrado na tela inicial ou Opções → Idioma troca o idioma. O registro continua em inglês para que o suporte técnico possa lê-lo.
- **Novo: atualizar o app carregando o ELF novo:** se ele for mais novo que o app instalado, atualiza o app, sem copiar por FTP. Depois de enviar um comentário, o PS5 mostra o número dele.
- **Melhorado:** console e unidade mostrados com clareza (série do modelo, emparelhada ou não); melhor ordem na lista (arquivos auxiliares com o app deles, pastas de dados com o nome de um jogo no bloco do jogo, arquivos de instalação na pasta de um app com esse app); pastas desconhecidas num pendrive são "conteúdo incerto"; o Payload Manager e outros programas em segundo plano continuam rodando quando não são afetados; o PS5 Cleanup tenta remover as pastas de montagem vazias do ShadowMount uma por uma (comentário #482); fotos e vídeos: uma captura recusada ou lenta não para mais o resto (comentários #796, #510); se a Sony se recusar a excluir um jogo, há uma segunda tentativa e o registro indica o motivo (#452, #731); registro mais preciso com caminho, dono, permissões, programas em segundo plano e tempos (comentários #751, #783, #812); textos mais claros (comentários #348, #587).
- **Corrigido:** complementos e atualizações de jogos do ShadowMount não aparecem mais como restos, saem junto com o jogo; pastas sem direitos de acesso são liberadas e excluídas por completo (comentários #454, #669, #692, #710, #714, #718); apps homebrew com pastas privadas e pastas privadas que nem o próprio programa pode abrir não param mais no meio (comentários #744, #751); o cache da web e as informações de complementos de jogos de PS4 saem junto com o jogo (comentários #587, #268, #312, #541); a exclusão não fica mais minutos em "Preparando …"; o controle pelo navegador num celular na vertical cabe na tela; os textos em espanhol e português não são mais cortados.

[Todas as mudanças da 1.5](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases/tag/v1.5) (em inglês e alemão)

</details>

Versões anteriores: [todas as releases](https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases)

<a name="compatibilidade"></a>
## Compatibilidade

Segundo os comentários dos usuários, o PS5 Cleanup roda no PS5, PS5 Slim e PS5 Pro com firmware 4.03 a 13.60. Para 7.61 só há um relato até agora, e ele foi negativo; se você estiver nesse firmware, analise primeiro no modo de teste. Ele é desenvolvido e testado num PS5 Pro (CFI-7021) com firmware 12.00. Você pode informar o seu console e o seu firmware em [Compatibility](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions/categories/compatibility).

## Solução de problemas

| O que acontece | O que ajuda |
|---|---|
| O ícone mostra "PS5 Cleanup não iniciado" | O carregador de ELF do jailbreak (porta 9021) não responde. Carregue o jailbreak de novo ou carregue você mesmo o `ps5cleanup_v1.5.elf`; o app se conecta sozinho. |
| O Payload Manager diz "URL unreachable" | Falta a resolução de nomes no PS5, normalmente porque o nanoDNS não está rodando. |
| Uma entrada fica porque está "em uso" | Um jogo ou programa ainda está usando os dados, muitas vezes um jogo suspenso. Reinicie o PS5 e exclua a entrada de novo. |
| Jogos do Playden não podem ser excluídos | Para isso o Playden precisa estar fechado. |
| A página do navegador não abre | O endereço aparece embaixo na tela inicial do PS5 Cleanup (normalmente porta 9100, senão a próxima livre até 9109). O celular ou o PC precisa estar na mesma rede doméstica. |
| Outra coisa não funcionou | Envie um comentário com 👎 no final; o registro me mostra o que aconteceu. Ou abra um [issue](https://github.com/xXBneutzerNameXx/PS5-Cleanup/issues). |

## O que o programa não toca

Software do sistema, emparelhamento da unidade de disco, conta de usuário, ativação e licenças reais, apps do sistema da Sony. Nada é instalado nem redefinido. O app para o PS5 só altera os bancos de dados da Sony de forma pontual: as entradas de dados salvos excluídos, informações de complementos danificadas de um jogo que você exclui e ícones que uma ferramenta colocou diretamente na lista de apps da Sony e que você escolhe excluir. Cada uma dessas alterações é verificada antes e feita por completo ou não é feita.

## Privacidade

O PS5 Cleanup não guarda nada no PS5 além do próprio ícone (e do app, se você o copiar) e dos **registros** (pendrive, senão no PS5): nada de configurações, nada de listas, nenhum dado mantido entre duas inicializações. "Desinstalar" no app (só com o ELF, "Remover" no final da exclusão) remove tudo de novo; os registros do pendrive ficam.

<details>
<summary><b>O que passa pela rede</b> (clique para abrir)</summary>

<br>

- **Aviso de atualização:** ao iniciar, o PS5 Cleanup pergunta uma vez ao GitHub (`api.github.com`) qual é a versão mais recente. Só essa consulta é enviada; como ao abrir qualquer site, o GitHub vê o endereço de internet. Sem internet nada acontece.
- **Obter atualização:** só se você escolher em Opções. Então o PS5 Cleanup baixa a versão nova do GitHub e verifica o tamanho, a soma de verificação e se é mesmo o PS5 Cleanup antes de salvá-la. Ela não é executada automaticamente; se algo der errado, a versão antiga fica sem alterações.
- **Controle pelo navegador:** a página vem do próprio PS5 e só responde a dispositivos da rede doméstica. Nada vai para a internet; no navegador não fica nada além das imagens dos ícones no cache (no máximo 10 minutos). Quando o PS5 Cleanup fecha, a página também some.
- **Comentários:** veja [Comentários](#comentarios); nada sai sem o seu "Enviar".

</details>

<a name="comentarios"></a>
## Comentários

**Direto do app:** no final (antes de "Reiniciar" ou "Sair") e em Opções, em "Dar minha opinião", o PS5 Cleanup pergunta rapidamente se tudo funcionou. É opcional, "Sem comentários" sempre funciona. Com internet o PS5 envia direto; sem internet ele mostra um código QR para o celular. Sem conta, sem PC.

<details>
<summary><b>O que o comentário contém</b> (clique para abrir)</summary>

<br>

Ele contém versão, edição (app, ELF ou navegador), idioma do sistema (só o código), carimbo de compilação, número do modelo, firmware, emparelhamento da unidade, pontos de entrada do jailbreak, armazenamento conectado, ShadowMount, números por área, nos erros códigos de erro curtos (passo, tipo de entrada, local, código), a sua resposta e, se quiser, uma nota curta. **Nunca é incluído: contas, senhas, endereços IP e MAC, número de série.** O principal aparece à direita da tela em "ISTO SERÁ ENVIADO"; nada sai até você escolher "Enviar".

**Com internet** o PS5 também envia o **registro limpo** (sem endereços IP, de e-mail e MAC, números de série e ID de usuário). Ele contém nomes de jogos e apps e caminhos de pastas do seu console, para que um erro possa ser rastreado. **Sem internet** o código QR só contém os dados e os números, sem registro; nada é guardado até você tocar em "Enviar" no celular. Como em qualquer visita a um site, o servidor vê rapidamente o endereço de internet; ele não é guardado. A página roda na Cloudflare em `feedback.ps5cleanup.workers.dev` ([aviso de privacidade](https://feedback.ps5cleanup.workers.dev/datenschutz?l=en), em inglês).

</details>

Mais detalhes: em [issues](https://github.com/xXBneutzerNameXx/PS5-Cleanup/issues), em [Discussions](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions) (modelo, firmware e resultado em [Compatibility](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions/categories/compatibility)) ou no psxtools.de, de preferência com o **registro**. Isso também funciona sem excluir nada: em Opções, "Salvar registro" o salva no pendrive, também no modo de teste.

<a name="comunidade"></a>
### 🗳️ Comunidade do PS5 Cleanup: a sua opinião conta!

**Qual PS5 você tem?** Me ajude a melhorar o PS5 Cleanup para os diferentes modelos de console e versões de firmware!

[**🗳️ Vote na enquete**](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions/4) · [**💬 Participe das discussões**](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions) · [**🎮 Informe a compatibilidade**](https://github.com/xXBneutzerNameXx/PS5-Cleanup/discussions/categories/compatibility)

## Licença e agradecimentos

O app para o PS5 (`1.5/`, `ps5cleanup_v1.5.elf`, `PS5Cleanup_App_1.5.zip`) está sob GPL-3.0-or-later (c) 2026 da_Chris86; o código da antiga versão para Windows está sob MIT. Texto da licença: [LICENSE](LICENSE); componentes de terceiros: [HINWEISE_LIZENZEN.txt](docs/HINWEISE_LIZENZEN.txt) (em alemão e inglês).

Obrigado a [drakmor](https://github.com/drakmor) (ftpsrv, ps5-hwinfo), [earthonion](https://github.com/earthonion) (ddd_status), John Törnblom (ps5-payload-sdk, ftpsrv), [seregonwar](https://github.com/seregonwar) (zftpd), aos autores do ShadowMountPlus e do PS5Upload e ao [Project Nayuki](https://www.nayuki.io/page/qr-code-generator-library) (biblioteca de código QR).

Obrigado a todos que ajudam com registros e comentários, e a todos que confiam no PS5 Cleanup.

Desenvolvido por da_Chris86 com Claude (Anthropic). Revisão de código independente: OpenAI Codex. Ideia, requisitos e testes no console real: da_Chris86.

**Uso por sua conta e risco: o que é excluído some para sempre.** Faça antes uma cópia dos jogos salvos, fotos, vídeos e de tudo o que for importante para você. Projeto comunitário não oficial, sem vínculo com a Sony. PlayStation e PS5 são marcas registradas da Sony Interactive Entertainment Inc.
