# PS5 Cleanup 2.0 – Todas as mudanças

**Firmware 14.xx**
- **Início no 14.00 a 14.42:** o ELF mostra a própria imagem na TV também nessas versões. Se o app estiver instalado e o kstuff e o ShadowMount+ estiverem rodando, ele abre o app.
- **Sem o kstuff** aparece um aviso claro do que falta. No navegador você pode usar o PS5 Cleanup mesmo assim.
- **Espera depois do kstuff:** no 14.xx, o PS5 Cleanup espera até 55 s se o kstuff acabou de ser carregado. Senão, o console pode travar.
- **ElNino** é reconhecido como jailbreak e aparece na barra de status.
- **Firmware acima de 14.42** ainda não foi testado. Nele o PS5 Cleanup só analisa e faz backup; excluir e restaurar chegarão com uma atualização.
- **Troféus de PS4 no 14.40 e 14.42:** excluir, fazer backup e restaurar funciona também nessas versões (testado no 14.42). A visão geral de troféus da Sony continua carregando.

**A nova interface**
- **Igual em todo lugar:** TV, app e navegador mostram os mesmos ícones. No navegador, agora você muda a ordem com um clique.
- **Ícones:** nomes longos ocupam até três linhas, para você reconhecer cada jogo na hora. Se não bastar, o nome corre no ícone selecionado.
- **Ícone aberto:** o que vai junto é uma linha só, que abre com → e fecha com ← – por exemplo, todos os complementos ou todos os arquivos de instalação de um jogo.
- **Cartão de informações:** à esquerda você vê o que a linha selecionada contém e o que acontece depois de excluir, além de pastas, origem (ShadowMount, Store, disco ou fPKG), identificador e conta.
- **Barra de status:** modelo, firmware, todas as unidades com o espaço livre, o emparelhamento da unidade e o jailbreak estão sempre visíveis.
- **Programas sem ícone próprio** aparecem um a um em Mídia, com a imagem do próprio programa. Os programas do pendrive ficam juntos em um ícone.
- **Payload Manager:** o que ele baixou está no ícone dele. O que você mesmo enviou é uma linha separada, e o PS5 Cleanup pergunta de novo antes de excluir.
- **Cópias do banco de dados de apps da Sony** que um programa como o ps5-db-restore guardou em uma pasta aparecem uma a uma com a data. Assim não somem por engano junto com outro programa.
- **Nomes corretos:** jogos salvos de jogos de PS5 que não estão mais instalados agora têm o nome do jogo. Antes às vezes aparecia só o identificador ou até o nome de outro jogo.
- **Várias listas de troféus:** se um jogo tem mais de uma, como DRIVECLUB e DRIVECLUB BIKES, cada uma mostra a própria imagem.
- **Versão de PS4 e de PS5:** se você tem as duas versões de um jogo, elas são identificadas – também nas imagens e nos vídeos.
- **Arquivos de instalação:** o PS5 Cleanup lê no arquivo PKG se é o jogo, uma atualização ou um complemento e mostra no lugar certo.
- **Os restos ficam com o jogo:** pastas de jogo vazias, notas da sincronização com a nuvem, ajustes de compartilhamento e informações de jogos em discos USB ficavam soltos em “Outros”. Agora você os encontra no jogo. Se não resta mais nada de um jogo, os restos dele ficam em “Outros” em uma só linha.
- **Progresso da análise:** porcentagem e tempo restante seguem o tempo real em vez de saltar. Cada unidade agora mostra o próprio andamento, e um contador mostra quantos tamanhos já foram contados.

**Backup e restauração**
- **Pastas que faltam:** se no PS5 faltam as pastas de jogos salvos ou troféus, o PS5 Cleanup agora as cria. Antes você precisava iniciar o jogo uma vez. Suas próprias pastas no SSD M.2 entram no backup, mas, como na 1.9, não são oferecidas para restaurar. Se precisar delas, copie você mesmo da unidade.
- **Tudo ou nada:** um jogo salvo, um conjunto de troféus ou uma captura volta completo, ou tudo fica como estava. Mesmo que você cancele no meio, nada fica pela metade.
- **Ver o que volta:** capturas que não estão mais no PS5 mostram a miniatura do backup. Jogos e listas de troféus também pegam a imagem de lá.
- **A conta certa:** as capturas voltam para a conta a que pertencem. Se a conta de um backup não existe no console, nada dessa conta volta, e a página avisa. **Se um dia você reinstalar um PS5:** faça antes também o backup da própria Sony e restaure-o primeiro. Sem ele, a sua conta recebe um novo número interno, e o PS5 Cleanup 2.0 não consegue restaurar os dados dessa conta.
- **Nome e ID da conta no backup:** cada conta agora é guardada com nome e ID da conta, também no formato para o Uso Remoto. Assim, depois de configurar tudo de novo, você ainda sabe qual era de qual conta. O PS5 Cleanup só lê o ID da conta e nunca o altera.
- **Aviso de backup:** se exatamente este estado estiver no backup, ao excluir aparece que você pode restaurá-lo.
- **Backups da 1.9** continuam funcionando. Para imagens e vídeos, todas as contas do backup precisam continuar no PS5. Se o backup não tem jogos salvos nem troféus, as imagens e os vídeos dele não voltam – faça um novo backup com a 2.0.

**Privacidade**
- **Registros:** o número interno da sua conta e o identificador do seu console não aparecem mais no arquivo de registro. O nome e o ID da conta nunca estiveram lá.
- **Nome e ID da conta:** estão só na sua tela e no seu backup. Quem tiver a sua unidade pode lê-los lá.

**Melhorado**
- **Análise mais rápida:** várias unidades são lidas ao mesmo tempo, e a maioria dos arquivos de programa só uma vez.
- **App fechado pelo menu PS:** o PS5 Cleanup então termina direito e começa do início na próxima vez, em vez de continuar de onde parou.
- **Os tamanhos** agora aparecem também nas linhas bloqueadas.
- **Comentários** agora também podem ser enviados depois do backup e da restauração.
- **Instalações em andamento** não são tocadas.
- **Novos apps reconhecidos**, por exemplo Prospero Horizon, PartyLink e BuzzCast. No Prospero Horizon, os mundos do Minecraft do perfil principal aparecem um a um.
- **Sempre gratuito:** nas opções agora está o endereço desta página. Aqui o PS5 Cleanup é sempre de graça. Se você pagou por ele em algum lugar, não precisava.

**Corrigido**
- **Uma pasta ilegível** segurava também todo o resto. Agora só essa pasta fica, e o resto é excluído (#3005).
- **Jogo aberto e troféus:** os troféus podiam ser excluídos com o jogo ainda aberto, e o jogo salvo ficava. Agora o jogo é fechado antes.
- **Um ícone morto ficava** porque outros títulos tinham as mesmas informações de pacote (#2910).
- **Jogos ocultos:** se você tinha ocultado um jogo na biblioteca, ficava um ícone morto depois de excluir. Agora ele some.
- **Jogo do ShadowMount em execução:** o PS5 Cleanup agora o fecha antes de parar o ShadowMount. Se o jogo continuar montado mesmo assim, a página de resultado diz o motivo real (#3200).
- **O app não abria sem o kstuff** e nada dizia por quê. Agora o PS5 Cleanup avisa antes (#3122).
- **“Analisar novamente”** mostrava por um instante a porcentagem da vez anterior.
- **Singular e plural** de imagens e vídeos agora estão certos em todos os idiomas (#2859).
- **Memória:** analisar várias vezes seguidas ocupava cada vez mais memória. Isso acabou.

Testado em PS5 Pro com firmware 12.00, 13.60, 14.23 e 14.42.
