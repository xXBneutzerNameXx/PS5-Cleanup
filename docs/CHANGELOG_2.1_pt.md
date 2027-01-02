# PS5 Cleanup 2.1 – Todas as alterações

Só correções, sem funções novas.

**Corrigido**
- **Jogos da sua biblioteca:** se você já tinha desinstalado um jogo seu, às vezes ele ainda aparecia como jogo e os restos dele não podiam ser excluídos. Agora só os restos saem. O jogo continua na sua biblioteca (#3640, #3643, #4215).
- **Ícones sem jogo:** se o PS5 se recusar a removê-los, o PS5 Cleanup agora também consegue remover os ícones de jogos de PS5 que são seus.
- **Nomes corretos:** os jogos salvos e os restos de jogos excluídos agora têm o mesmo nome que na sua biblioteca e não mais, por exemplo, “RebelSettings” (#3646).
- **Unidades USB grandes:** pastas com muitos milhares de arquivos são verificadas mais rápido (#2982, #2999, #3668). Mesmo com um backup grande na unidade, os tamanhos agora são calculados em segundos, não em minutos.
- **Troféus de PS4:** backup, exclusão e restauração agora funcionam também quando os contadores do PS5 não batem com a própria lista dele (#3431, #3590, #3591, #3647, #3794, #3862). O que você marca volta, mesmo que o PS5 já tenha troféus desse jogo. Funciona em qualquer ordem, também misturados com troféus de PS5 e depois de excluir todos. O resumo dos seus troféus de PS4 não aparece mais como item próprio na lista: o PS5 Cleanup o mantém correto ao excluir e restaurar. Se ele já estiver danificado, o PS5 Cleanup pergunta depois da verificação se deve repará-lo. Os troféus em si não são alterados.
- **Alguns restos ficavam** quando havia espaço não usado no banco de dados da Sony. Agora eles saem (#3674).
- **Backups grandes,** com bem mais de mil imagens e vídeos, paravam no meio porque a memória enchia. Agora eles vão até o fim (#3853).
- **Alguns vídeos ficavam** mesmo depois de o PS5 aceitar a exclusão. Agora o próprio PS5 Cleanup exclui esses vídeos em seguida (#3818, #3820).
- **Alguns ícones e apps ficavam** se o PS5 respondesse devagar uma vez (#3735), se o banco de dados da Sony citasse o jogo em mais um lugar (#3224, #3870) ou se a pasta do app já não existisse (#2323, #2959). Agora eles saem.
- **A pasta “_tmp_sdmemory” junto aos seus dados salvos** não podia ser excluída. Agora ela sai, desde que nenhum jogo nem outro app esteja aberto (#4208).
- **Jogos pelo ps4mount:** o PS5 Cleanup agora espera tempo suficiente até o ps4mount fechar (#3473, #3916). Com o PS5 Cleanup aberto como app, nunca dava para fechar o ps4mount, e os jogos ficavam. Agora funciona (#3752, #4091).
- **Serviço da Sony ocupado:** enquanto outro programa registra jogos, por exemplo o Kraken Mount, o PS5 não responde por cerca de 20 segundos. O PS5 Cleanup agora espera em vez de desistir (#2743, #3735, #4044).
- **Jogos ocultos:** o PS4Mount e o Home Screen Manager às vezes ocultam seus jogos instalados por alguns segundos. O PS5 Cleanup agora espera até eles voltarem e, enquanto isso, não exclui nada.
- **Kraken Mount:** Ao excluí-lo, agora também são excluídos os pequenos arquivos de notas dele sobre os seus jogos instalados. Até agora eles ficavam e só podiam ser excluídos junto com o jogo.
- **Menos coisas ficam para trás:** Se um único arquivo não puder ser excluído, só ele e as pastas em que está permanecem. Todo o resto é excluído. Se você marcou jogos no armazenamento expandido, no SSD M.2 ou no USB, eles agora também são excluídos mesmo quando outro programa tem jogos montados. “Limpar tudo” continua sem tocar no SSD M.2, a menos que você o inclua expressamente. Os programas em segundo plano têm mais tempo para fechar.
- **Playden:** Jogos da GOG, Epic e EA, assim como os importados, agora podem ser excluídos da mesma forma que os da Steam. Se o Playden não responder na hora, o PS5 Cleanup pergunta de novo em vez de desistir.
- **Muitos itens:** o PS5 Cleanup agora precisa de bem menos memória, mesmo que você exclua muitas imagens e vídeos de uma vez ou que a página “Excluir para sempre?” fique aberta por muito tempo (#3792, #3795).
- **Backup de imagens e vídeos:** se não der para saber a qual conta uma captura pertence, ela agora conta como não salva. Antes aparecia “salva”, mas não era possível recuperá-la.
- **Comparação depois de excluir:** as capturas excluídas agora também contam (#3600). Não aparece mais como só parcialmente possível quando a pasta vazia do último app também sai.
- **Depois de recuperar um app,** os dados dele não dizem mais “não está mais no console”.

**Mais claro**
- **“Limpar tudo”** agora diz no próprio botão que os seus jogos também são excluídos.
- **Seus próprios jogos e saves:** se uma pasta tiver saves ou jogos que só você tem, agora aparece “some para sempre”, por exemplo no RPCS3, no ProsperoEden ou na pasta de importação do Playden. Até agora às vezes aparecia “configurar de novo” ou “baixar de novo”. Essas pastas só são excluídas se você marcá-las uma a uma ou limpar tudo, e a última pergunta antes de excluir cita cada uma delas.
- **Intocado de propósito:** se algo no PS5 for diferente do que o PS5 Cleanup conhece, ele não mexe nisso. Agora isso está dito com clareza e não parece mais um erro.
- **Jogo ainda aberto ou ShadowMount ainda ativo:** essas entradas agora aparecem na lista como “inalterado” e não mais como “erro”.
- **Pouca memória:** se o PS5 Cleanup parar um backup ou uma recuperação por causa disso, agora ele diz o motivo e o que ajuda. Se faltar memória ao excluir, o banco de dados da Sony nunca fica alterado pela metade.
- **Traduções:** textos confusos foram melhorados em oito idiomas.
- **Registro:** ele informa o motivo de cada recusa. Assim encontro erros mais rápido. Ele também mostra, logo depois da busca, o que poderia dar problema mais tarde. Se você responder “Não” no feedback, agora também vai a lista de tudo o que o PS5 Cleanup encontrou.
