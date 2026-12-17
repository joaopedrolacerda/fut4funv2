# Fut4Fun • montagem e validação da interface

## Estado da migração

O AFutGameMode cria AFutHUD. Ele instancia UFutMenuWidget e UFutMatchWidget diretamente em C++. O menu constrói uma árvore UMG quando não há composição no Designer. O HUD da partida pinta em coordenadas locais do widget. O menu usa a escala DPI do projeto, rolagem vertical e painel à esquerda entre 460 e 540 unidades. As duas classes aceitam derivados Blueprint. UFutMenuWidget não depende da infraestrutura de navegação do CommonUI. A navegação usa o foco nativo do Slate e controles do GameAndUI.

O vestiário permite trocar os 12 jogadores de P1 e P2, confirmar ou descartar. A prévia atual mostra número, nome e destaque do atleta se DT_Roster existir. A arena exibe os dois atletas em 3D. A escolha provisória altera malha e cores até confirmar ou voltar. As salas utilizam convites Unreal em rede local e até oito jogadores. A tela de atualizações consulta publicações e abre o navegador. Transferência de anfitrião, aviso de redirecionamento, Cloudflare e autoatualização não fazem parte do fluxo implementado.

## Montagem no Designer

1. Para usar o menu C++ sem customização, mantenha MenuClass e MatchClass vazios no HUD. Para editar o layout, crie WBP_FutMenu como Widget Blueprint derivado de UFutMenuWidget. Monte primeiro os dois campos obrigatórios antes de compilar.
2. Use um Overlay em tela cheia, com imagem ou vista do campo no fundo. Sobre ele, adicione UBackgroundBlur chamado **Blur**, força 4, raio automático, alinhamento vertical Fill, alinhamento horizontal Center. Aumente para 7 em pausa. Use fundo sólido azul-escuro no modo de qualidade baixa.
3. Sob Blur, adicione SizeBox de largura 560, Border com preenchimento 36 × 26 e cantos de raio 22, ScrollBox vertical e UVerticalBox chamada **MenuBody**. Ative Is Variable em Blur e MenuBody. Deixe MenuBody vazia. O código substitui seus filhos ao mudar de tela. Coloque logo e imagens permanentes como irmãos externos. Ative rolagem ao receber foco.
4. Em Project Settings > User Interface, confira escala por lado menor. Comece com 720 → 0,667, 1080 → 1,0 e 2160 → 2,0. Preserve texto legível em 1280 × 720, 1280 × 800, 1920 × 1080, ultrawide e 4K. Confira margens seguras em telas estreitas e o lobby com oito nomes.
5. Use títulos em negrito de 32–36 pt, botões de 16 pt e texto de 14–16 pt. Cores de referência em RGB linear incluem fundo (0,009 / 0,018 / 0,044), ação primária (0,30 / 1 / 0,68) e texto claro. Sempre mostrar os nomes Azul e Coral. Para foco use contorno de alto contraste de 2 px além da escala. Preserve contraste mínimo de 4,5 para 1 para texto comum.
6. Crie WBP_FutMatch derivado de UFutMatchWidget somente para camadas adicionais. Não duplique placar, energia, potência, recarga, estatísticas ou mira. O widget é HitTestInvisible para permitir o traço no mundo.
7. Derive BP_FutHUD de AFutHUD, atribua MenuClass e MatchClass. Em um GameMode derivado de AFutGameMode, escolha BP_FutHUD e aplique-o à partida. Confirme que o controlador continua AFutPlayerController. Teste no mapa Entry em Standalone. Evite o mapa original do template com regras próprias.

## Movimento e som

- Crie as animações opcionais EntryAnim de 200 ms, ExitAnim de 105 ms, HoverAnim de 100 ms e SelectAnim de 90 ms com tangentes ease-out. Anime uma camada decorativa, como logo ou faixa luminosa. MenuBody já anima opacidade e translação de 14 unidades via C++. Os botões já interpolam a escala até 1,022 e a opacidade de 0,84 a 1. Não anime as mesmas propriedades duas vezes.
- Para EntryAnim faça a faixa crescer horizontalmente de 0,75 a 1. Para ExitAnim diminua a opacidade da faixa até zero. Para HoverAnim use um pulso de brilho curto. Para SelectAnim contraia o logo em 2% e solte. Não use loop nem bloqueie entrada em pausa.
- Atribua HoverSound e ClickSound com USoundBase se quiser substituir as amostras. Por padrão UFutAudioSubsystem busca S_Hover, S_Click, S_Kick, S_Post, S_Goal e S_Crowd em /Game/Fut4Fun/Audio. Ative Looping apenas em S_Crowd. Inclua a pasta de áudio e a tabela em diretórios adicionais de cook para garantir referências dinâmicas. Antes da importação, eventos pontuais têm tons simples. A torcida contínua requer S_Crowd.
- Para a prévia 3D, associe um SceneCapture2D a render target transparente, isole um AFutCharacter de apresentação sem colisão, use pose ociosa e luz de recorte. Mostre a captura em Image fora da MenuBody. Exponha o índice temporário do vestiário ao Blueprint se usar esse fluxo. Desative captura quando a página estiver oculta.

## Dados e testes

O exportador Tools/Data/export_roster.py recebe o diretório do projeto Godot, lê arena.gd e gera DT_Roster.csv com 12 linhas. Cada cor é convertida de sRGB para linear e gravada em formato FLinearColor. Importe como DataTable baseada em FFutRosterRow. Nenhum .tres de jogo foi encontrado. O slot FutPreferences armazena identidade, atletas, campo, regra de contato, limite, volume, torcida e cursor.

- Testar mouse, Tab, setas, Enter, D-pad, botão de confirmação do controle e Esc/B. Conferir foco inicial, retorno, entrada de nome, convite digitado ou colado, feedback no hover e som ao confirmar. Testar envio de convite inválido, falha de rede, sala cheia, troca de equipe e start sem adversário.
- Confirmar que Treino inicia sem meta de gols e que 1 × 1 respeita 1, 3 ou 5. Conferir energia dos dois atletas, barra de força, recarga, mira apenas durante carga, gol, fim, gols/chutes/defesas e reinício. Esc cancela primeiro o foco na bola e depois pausa a partida local. F1 volta ao menu.
- Alterar volume, M e F2, fechar o jogo e reler os ajustes. Validar reconexão sem substituir a sala pelos dados de save. Em pausa conferir retomada por teclado, controle e botão, inclusive ausência de clique residual na bola.
- Revalidar no build empacotado com os assets importados. Validação visual e de navegação requer execução no Editor.

