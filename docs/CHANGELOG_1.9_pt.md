# PS5 Cleanup 1.9 – Todas as mudanças


**Backup e restauração**
- **Uma página, duas abas:** backup e restauração têm a mesma cara da lista ao limpar – com imagens dos ícones, um bloco por jogo ou app e marcações. O touchpad abre a página em quase qualquer tela (não durante a verificação nem a exclusão e não na página de resultados) e troca de aba; □ marca ou desmarca tudo na aba. Ao abrir, nada está marcado.
- **O que entra no backup:** jogos salvos, troféus (PS4 e PS5), imagens e vídeos, apps e homebrew com os seus dados – também o homebrew que o PS5 mostra em Jogos (como pasta do programa) e os ícones de ferramentas. Os jogos em si, caches, arquivos de bloqueio e o próprio PS5 Cleanup não entram; a entrada do jailbreak só se você marcar.
- **Para onde:** para a pasta `PS5-Cleanup-Sicherung` no pendrive ou no M.2, separada por console; se houver os dois, o PS5 Cleanup pergunta. O backup fica em arquivos com partes de menos de 4 GB – funciona também em FAT32. O armazenamento estendido não é destino; sem pendrive e sem M.2 aparece um aviso em vez de uma página vazia.
- **Só o que mudou:** o que já está no backup não é copiado de novo. O botão mostra antes o que vai acontecer (por exemplo 13 itens · 2,1 GB) e o espaço livre – ou que ele não basta.
- **Jogos salvos com “Estado anterior”:** nos jogos salvos, o backup guarda também o estado anterior. Ao restaurar, → alterna entre o estado mais recente e o anterior.
- **Progresso:** uma página própria com porcentagem, GB, velocidade e tempo restante. Cancelar funciona na hora, mesmo no meio de um arquivo grande.
- **Restaurar:** o que falta é adicionado, o que difere é substituído (o que você marcar); o que for mais novo no PS5 só depois de perguntar, troféus existentes nunca. O cabeçalho de um bloco mostra o estado do backup e quantas partes faltam ou estão diferentes. Depois de “Limpar tudo”, a página abre direto em Restaurar.
- **Registrado de novo:** o PS5 Cleanup registra de novo nas listas da Sony os jogos salvos e capturas restaurados – eles voltam a aparecer com o seu jogo e na Galeria de mídia. Os apps são reinstalados pelo instalador da Sony e os ícones de ferramentas são registrados de novo.
- **Com imagens dos ícones:** ao restaurar, também troféus, imagens e vídeos mostram a imagem do ícone do seu jogo – em jogos excluídos, pelos jogos salvos ou capturas do mesmo jogo no backup. Se faltar a imagem de um app no PS5, ela vem do backup.
- **Restaurar troféus:** os jogos de PS4 voltam a ser registrados nos totais de troféus da conta. Totais existentes são completados, nunca substituídos – só totais vazios, que o PS5 criou sozinho depois da exclusão, são trocados pelos do backup. Os troféus de PS5 só voltam junto com a sua lista. Se algo não bater, tudo fica como estava.
- **Depois de restaurar,** o PS5 Cleanup pergunta se o PS5 deve reiniciar agora ou mais tarde.
- **Seguro mesmo se algo der errado:** o PS5 Cleanup reconhece na próxima vez um backup ou uma restauração interrompidos; o que foi restaurado pela metade continua marcado e o backup anterior é mantido. Se o pendrive for desconectado ou o PS5 entrar em repouso, a página diz o que aconteceu e o que fazer. Com pouca memória, o PS5 Cleanup para de forma limpa. Durante o backup e a restauração, o PS5 Cleanup mantém o PS5 acordado – como ELF e como app.
- **O backup é protegido:** “Limpar tudo” nunca o exclui; na lista ele aparece bloqueado. Só dá para excluí-lo com “Excluir backup” nas Opções – no pendrive e no M.2, depois de você confirmar e só se houver um backup.
- **Backup de uma versão mais nova:** se um backup foi feito por uma versão mais nova do PS5 Cleanup, o PS5 Cleanup avisa que você precisa atualizar primeiro e deixa o backup sem alterações.
- **No modo de teste** nada é restaurado. No registro enviado, a identificação do console aparece oculta.
- **Backup e restauração no navegador:** a lista agora rola com a roda do mouse e a barra de rolagem.

**Troféus**
- **Troféus de PS4 – a visão geral não carregava mais:** até a 1.8, inclusive, excluir troféus de PS4 podia danificar a visão geral de troféus do PS5 (não é possível carregar), e um jogo de PS4 podia travar ao iniciar – os totais de troféus da conta ainda listavam o jogo. A 1.9 retira um único jogo de PS4 dos totais de troféus ao excluir e subtrai seus troféus, mesmo que alguns tenham sido conquistados; se algo não bater, o PS5 Cleanup não altera nada. A lista de um jogo de PS4 com progresso só é excluída junto com o progresso.
- **Avisos conforme o jogo e o estado dos troféus:** se um jogo de PS4 pode sair sozinho ou só junto com todos os troféus de PS4 da conta, a caixa agora diz isso para essa conta. Nas listas de troféus ela informa se o jogo ainda está lá e se a lista pode sair sozinha ou só com o seu progresso; a lista de um jogo de PS4 instalado fica enquanto o jogo estiver lá.
- **Os troféus de PS4 de uma conta andam juntos:** se você marcar os totais de troféus, o progresso de todos os jogos de PS4 dessa conta vem junto; o último jogo de PS4 de uma conta só sai junto com os totais de troféus.
- **Troféus de PS5:** se a lista de um jogo de PS5 era excluída sem o seu progresso, o PS5 não conseguia mais carregar nenhum troféu. Agora a lista só é excluída junto com o progresso.
- **Os troféus de um jogo no armazenamento estendido** agora pertencem a esse jogo.
- **Parado no meio dos troféus de PS4 de uma conta:** as partes restantes dessa conta ainda são excluídas até o fim, para nada ficar pela metade.

**Novo**
- **Árabe, russo, polonês, turco:** os textos na TV, no app e no navegador; o registro continua em inglês. A fonte agora inclui cirílico; as letras árabes são ligadas e escritas da direita para a esquerda (#1709, #1638, #1961).
- **Pastas de coleção divididas:** pastas como `games`, `saves`, `roms` ou `backups` dentro da pasta de dados de um programa são divididas em seus itens. O que pertence claramente a um único item, como a sua cópia na nuvem, vai junto com ele. O que poderia pertencer a mais de um item, e pastas de coleção com links ou com itens demais, ficam com o programa por segurança.
- **Atribuição a partir dos seus comentários:** nomes que apareciam muito em “Outros” nos registros agora pertencem ao seu programa – reconhecidos pelos próprios arquivos do programa.
- **Reconhecido pela própria pasta:** se um programa deixa marcas reconhecíveis na sua pasta, o PS5 Cleanup atribui a pasta a ele – mesmo sem o arquivo do programa.
- **“Limpar tudo”** só oferece o M.2 como unidade extra; o armazenamento estendido e os pendrives nunca são tocados.
- **“Limpar tudo” e jogos no armazenamento estendido:** os jogos em si ficam. As informações e imagens dos ícones deles no SSD interno agora saem junto – o PS5 Cleanup avisa; sem PSN a imagem do ícone pode faltar depois.
- **Cache de imagens da loja e informações de jogos em unidades USB:** aviso ao marcá-los um a um – sem PSN, depois podem faltar imagens dos ícones (GitHub #9).
- **Novos ícones das áreas** na visão geral.
- **Total acima da lista:** acima de cada lista aparece o total da sua aba.
- **PS5NAS** (`/data/ps5share`) pertence ao seu ícone; a linha nomeia o cofre de senhas.

**Melhorado**
- **Registro para encontrar erros:** o registro agora também anota cada pergunta com a resposta escolhida, o que não pôde ser lido na verificação (com a resposta do PS5), as permissões ao iniciar e, no backup e na restauração, cada item escolhido com seu estado – assim os problemas podem ser rastreados sem perguntar.
- **Registro:** um firmware mais novo que 13.60 é indicado expressamente; se nem tudo pôde ser lido, o primeiro arquivo afetado é citado com o motivo; arquivos na área do sistema que não são de fábrica são listados.
- **Análise mais rápida:** com um pendrive conectado, o PS5 Cleanup guarda uma lista de notas dos arquivos de programa que já leu e só lê de novo os que mudaram; os tamanhos são contados com várias threads. A visão geral aparece quando os tamanhos estão contados (no máximo 30 s – o resto é contado em segundo plano).
- **Jogos no armazenamento estendido:** a info do ícone no SSD interno agora aparece no bloco do jogo.
- **Imagens e vídeos sem o app:** o serviço da Sony só os exclui dentro de um app. Se o app estiver fechado (controle pelo navegador ou só o ELF), o PS5 Cleanup agora o abre sozinho e depois exclui. Se não for possível abri-lo, a página de resultados diz por quê e o que fazer.
- **Jogo salvo de um jogo em execução:** um jogo salvo não pode ser excluído enquanto o seu jogo estiver aberto (também em segundo plano). A página de resultados agora diz isso em vez de pedir o registro.
- **Jogo ainda em parte presente:** se a Sony ainda está excluindo um jogo grande em segundo plano, a página de resultados agora diz que isso não é um erro e que você deve verificar de novo em alguns minutos (#2409).
- **Página de resultados:** linhas com imagens e vídeos aparecem como na lista (jogo e parte).
- **Caixa “Novidades em …”:** vem só do servidor e assim nunca mostra uma versão antiga.
- **Registro depois do modo de repouso:** se o pendrive sumiu por um momento ao acordar, o arquivo de registro é aberto de novo e continua.
- **Títulos em todos os idiomas** são escritos corretamente em maiúsculas (polonês, turco, russo), e tamanhos abaixo de 1 KB estão traduzidos.
- **“PS5 Cleanup”** nunca é dividido em duas linhas.
- **Polonês e russo:** as palavras depois dos números ficam na forma certa.
- **Navegador:** nomes longos demais rolam na linha marcada como na TV em vez de serem cortados; o rodapé fica menor em vez de escorregar.
- **Mais dados atribuídos:** as configurações do nexHEN e os ícones da sua toolbox formam um só bloco; as pastas de dados de Ghost Play, Ghost Launcher, WheelPad, SmashStation Ultimate, BarrelRollPS64, Mariachii, Disc Dumper, EarthRitu e outros agora pertencem ao seu app.
- **Mais dados atribuídos:** Super Odyssey (seu próprio jogo e o arquivo de chaves prod.keys – marcado em vermelho, perdido de vez após a exclusão), Ghost VR (mods e login) e PS5 Volume Bridge agora pertencem ao seu app.
- **Ainda mais atribuído:** Kodi (PS5MC) com add-ons e biblioteca de mídia – marcado em vermelho –, garlic-worker, VIVR e ps5-mvfg, PKG Folderizer, PS5Upload, trophies360 e outros.
- **Jogo que só restava no banco de dados de apps da Sony:** se um jogo só constava lá e seu grupo de jogo citava uma versão não instalada, tudo ficava. A 1.9 remove essa entrada quando nenhum usuário a tem mais (#2181).
- **Apps em pastas com número de versão no nome**, como Home Screen Manager ou PS5 PC Game Launcher, agora pertencem ao seu ícone em vez de “Outros” (#2514).
- **Muitíssimas entradas:** com mais de 3.000 entradas a exibição do app ficava sem memória e reconectava. A 1.9 obtém mais memória do sistema para isso (#2592).
- **Erro de inicialização 0x80020008:** o PS5 Cleanup verifica se a interface roda mesmo assim; se não, tenta mais uma vez e diz o que fazer; o código fica no registro.

**Corrigido**
- **Pendrive travado:** um arquivo de programa num pendrive lento ou com defeito podia segurar a análise por minutos (#2031, #2162). Agora conta como não legível após 20 s.
- **Modo de repouso durante a análise:** depois podia aparecer 0 bytes em tudo no pendrive. Agora, ao acordar, o PS5 Cleanup espera até 30 s pela unidade e analisa de novo; se ela não voltar, o registro informa.
- **“Não foi possível abrir o teclado”** ao apertar △ no navegador em “Limpar tudo” antes de digitar EXCLUIR corretamente. Agora só pede para digitar a palavra.
- **Uma pasta de programa com uma pasta de backups dentro** avisava sobre backups na sua entrada de configurações, embora os backups já fossem uma entrada própria.
- **Navegador e TV:** quando um nome precisa de três linhas, o texto abaixo começa mais embaixo em vez de encostar nele.
- **Um app com ID começando por FAKE78** (como o Playmuth) aparecia no bloco do Playden. Agora só aparecem lá os apps que realmente pertencem ao Playden.
- **Arquivo com caracteres de controle no nome:** se a pasta de dados de um app tinha um arquivo assim, o PS5 Cleanup parava por segurança. A 1.9 o exclui junto com a pasta do app e informa o motivo no registro (#2308).
- **Falha ao iniciar:** se o kstuff tinha acabado de ser carregado, mudar para o app podia derrubar o console. Nesse caso o PS5 Cleanup agora espera até 20 s.
- **Licença falsa que ficava:** se um jogo tinha só um ícone do ShadowMount e um arquivo de jogo no SSD interno, sua licença falsa ficava após “Limpar tudo”. Agora ela vai junto com o arquivo de jogo.
- **Restos após “Limpar tudo”:** dados do Kraken Mount e um cache de homebrew ficavam para trás. Agora o PS5 Cleanup encontra os dois.
- **O cache web da interface do ELF** aparecia em Outros. Agora pertence ao PS5 Cleanup e é removido ao desinstalar.
- **Falha rara da interface ao desenhar** (desde a 1.4) corrigida.
