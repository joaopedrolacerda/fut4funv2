# Relatório de migração Fut4Fun

## Resultado e limites

Projeto existente **fut4fun**, Unreal Engine 5.9, Windows x64. O mapa de demonstração continua como abertura do Editor. O jogo usa /Engine/Maps/Entry e o GameMode C++ cria o fluxo da partida. Inicie com o projeto em modo -game ou Standalone no mapa Entry. Cópias da configuração original em Saved/Migration/PreCpp. A origem Godot permanece separada.

**Compilação aprovada em 14/12/2026.** UnrealBuildTool retornou Succeeded e código 0 para fut4funEditor Win64 Development. Gerou Binaries/Win64/UnrealEditor-fut4fun.dll com MSVC 14.44.35230, Windows SDK 10.0.26100.0 e o componente .NET Framework SDK 4.8 instalado para SwarmInterface. O plugin Fab da engine avisou sobre a dependência ToolsetRegistry. A compilação de Editor não testa a distribuição empacotada, a aparência nem as sessões em rede.

Na integração foram ajustados o módulo ApplicationCore, as pastas de cook, as iterações de TObjectPtr na arena e na partida, os tipos de cores e as entradas locais. Os headers usam propriedades refletidas para as referências persistentes a objetos da engine. O teste Fut.Smoke foi compilado para iniciar uma partida local e interromper o foco. O teste chama o rig diretamente, sem simular o mouse.

Para repetir o build no PowerShell, na raiz do projeto

```powershell
& "$HOME\Epic Games\UE_5.9\Engine\Build\BatchFiles\Build.bat" fut4funEditor Win64 Development "-Project=$PWD\fut4fun.uproject" -WaitMutex -MaxParallelActions=4 -NoHotReloadFromIDE
```

| Área | Implementação examinada | Limite de paridade |
|---|---|---|
| Entrada | PlayerController, Enhanced Input em runtime para clique e cancelamento, leitura direta das demais teclas. Ctrl também eleva o chute do segundo jogador. A carga exige atleta disponível, sem gol, fim, queda ou carrinho, com nova validação no servidor. | Testar foco, captura e perda de foco em Windows. Migrar as teclas restantes para ações remapeáveis. |
| Simulação | AFutMatch com passo de 1/120 s, arena procedural, bola, energia, corrida, salto, carrinho, chute, placar e estatísticas. Plano XY, Z vertical, cm e cm/s. Exemplo de velocidade de corrida base 7,8 m/s para 780 cm/s. | Repetir os testes de campo do Godot, em especial trave, posse, gols e limites de contato. |
| Câmera | Clique em Visibility identifica IFutFocusable mantendo a carga. Rig único com blend inicial, lag de posição e rotação, Slerp, FOV e distância focal. FocusOn captura pose e lente atuais a cada mudança. Esc retorna ao acompanhamento antes de pausar. Nenhum corte explícito. | Confirmar troca entre duas bolas em cena de teste e cancelamento durante movimento. |
| Atletas | ACharacter, Manny/Quinn, sequências de base, animação com velocidade, direção, fase de chute, queda, traços dos pés e pelve, referência a Blend Space. | Faltam personagens humanos individualizados, texturas finais, rig e grafo de animação completos. |
| UI | HUD e widgets UMG nativos para início, vestiário, ajustes, atualizações, salas, lobby, pausa e partida. Blur, foco, hover, sons, estados e animações opcionais. SaveGame e áudio por subsistema. Dados de 12 personagens em Tools/Data/DT_Roster.csv. | Validar fluxo de gamepad, mouse, teclas e resolução. Finalizar animações e aparência dos widgets no Editor. |
| Rede | Servidor autoritativo Unreal, convite IPv4 e porta UDP 7777 com token, até oito jogadores. | LAN, sem compatibilidade com o protocolo Godot, túnel Cloudflare, migração automática do anfitrião ou reconexão por redirecionamento. Testar duas instâncias e desconexão. |
| Atualização | Consulta ao GitHub e abertura da página de releases. | Sem instalação automática. Publicação de arquivo Unreal próprio e verificação do pacote exigem um fluxo separado. |

## Execução verificada em 14/12/2026

Abra [Jogar-Unreal.bat](../Jogar-Unreal.bat) para iniciar em janela com a UE 5.9 local. Este atalho exige o Editor e o módulo compilado.

* O commandlet de Python terminou com código 0 e registrou Fut4Fun migration OK com renderização habilitada. O script menu_layout.py também retornou 0. Em Content/Fut4Fun há 55 assets da Unreal, incluindo 11 Blueprints, 24 assets de entrada, 6 sons, 2 texturas neutras, 11 assets de materiais e perfil de pele e uma tabela. O menu nativo continua ativo por padrão.
* Fut.Smoke passou com partida local, HUD, bola e dois atletas. FOV medido em graus 98,20 → 93,42 → 98,20. O cancelamento preservou a posição e o FOV instantâneos. Execução sem renderização ou áudio, sem clique real ou troca entre duas bolas. O log também registrou erros de inicialização LogAutomationTest (Condition failed) e conflito de porta 8000 no plugin MCP. O teste específico passou, sem validar esses serviços.
* Logs locais em Saved/Migration/FutImport3.txt, FutMenu.txt e FutTest.txt. Para repetir o teste, use o comando abaixo na raiz. Ele encerra apenas a instância de teste.

~~~powershell
& "$HOME\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "$PWD\fut4fun.uproject" -game /Engine/Maps/Entry -ExecCmds=Fut.Smoke -benchmark -fps=60 -seconds=15 -nullrhi -nosound -unattended -stdout
~~~

## Segunda rodada de testes visuais • 14/12/2026

Build Win64 Development do Editor aprovado. A sessão interativa em 960×600 confirmou o clique no treino e o retorno com Esc. Após as alterações, o vestiário alternou Davi, Theo e Luna e restaurou Davi ao voltar. A execução final do teste Fut.Visual em 1280×720 passou com entrada pelo viewport, carga, soltura, centralização, cancelamento e retorno. O FOV foi de 98,20° a 89,20° e voltou a 98,20°. O teste enviou também comandos de corrida, salto e carrinho para inspeção das poses. Não avalia biomecânica ou colisão do chute automaticamente.

[Capturas](../Saved/FutVisual/20261214_171941/) e [log](../Saved/Migration/FutVisual.txt). A grama agora usa material com suporte a instâncias. A geometria fixa e a torcida recebem sombras sem projetá-las, preservando projeção nos atletas e na bola. O aviso VSM deixou de aparecer no último teste. As mensagens de inicialização de automação e porta MCP ocupada são independentes do resultado do Fut.Visual.

O modo padrão usa Manny/Quinn, materiais PBR por equipe, poses nativas misturadas, ajuste de pés e rotações procedurais. Os 12 perfis compartilham duas malhas. Humanos individualizados, rosto, cabelo, uniformes de futebol e clipes de captura de movimento não foram produzidos. AnimBP e Control Rig personalizados continuam opcionais. A UI usa o painel nativo com prévia em tempo real. Testes sem áudio, sem controle físico e sem sessão LAN entre máquinas.

Para repetir em PowerShell na pasta do projeto

~~~powershell
& "$HOME\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "$PWD\fut4fun.uproject" -game /Engine/Maps/Entry -windowed -ResX=1280 -ResY=720 -UseFixedTimeStep -FPS=30 '-ExecCmds=Fut.Visual' -RenderOffscreen -unattended -nosound -nop4 -stdout
~~~

## Finalização e aceitação no Editor

1. Fechar a sessão antiga após salvar o trabalho. Abrir fut4fun.uproject, confirmar os plugins ativos e o módulo carregado. Seguir [automação](../Tools/EditorMigration/README.md) e conferir Output Log. Verificar DataTable, sons, entradas, Blueprints e compilação dos shaders.
2. Revisar WBP_FutMenuWidget com Blur e MenuBody conforme [guia UMG](UI.md). Criar as quatro animações de entrada, saída, hover e seleção, ligar sons e classes de widget no HUD e selecionar o HUD no GameMode usado. Conferir ordem de foco, rolagem, retorno, edição do convite e DPI em 1280×800 e 1920×1080.
3. Conferir a base de Manny/Quinn no personagem. Para malha humana usar IK Retargeter e conferir escala, orientação, raiz e sockets. Atribuir materiais com Albedo sRGB, Normal e ORM linear. Aplicar Subsurface Profile à pele, ajustar especular dos olhos e anisotropia de cabelo e tecido. Validar ao sol e à noite.
4. Derivar AnimBP de UFutAnimInstance com skeleton correto. Criar Blend Space de velocidade e direção, estados de salto, chute, queda e carrinho, nó Inertialization e Control Rig para offsets de pés e pelve. Atribuir AnimBP à classe realmente instanciada. Conferir contato com bola e gramado.
5. Validar Lumen e Virtual Shadow Maps com a arena. Ela cria UPostProcessComponent para a cena procedural. Para um mapa autoral, usar PostProcessVolume Infinite Extent, priorizar um único ajuste de exposição e tone mapper, preservar o foco da câmera.
6. Ajustar FocusSeconds, ReturnSeconds, offsets e curva Ease de 0 a 1, com tangentes horizontais nas pontas. Testar clique curto, carga longa, Esc durante aproximação e retorno, mudança de alvo e perda do alvo. Conferir DOF sem dificultar a leitura da partida.
7. Exercitar treino, local e LAN. Medir placar em 1, 3 e 5 gols, tempo de sprint, recarga de carrinho e restauração de preferências. Confirmar áudio com M, confinamento com F2, troca de câmera com Q, reinício com R e retorno com F1. Fazer build empacotado antes da distribuição.

## Terceira etapa — Atletas humanos, animações de futebol, controles, rede e empacotamento • 14/12/2026

* **Modelos humanos e uniformes (`Tools/Players/generate_players.py`, `Tools/EditorMigration/import_realism.py`)**: Gerados e importados 12 atletas individualizados (`SKM_Fut_00_Davi`..`SKM_Fut_11_Ivo`) + atleta customizado (`SKM_Fut_Custom`) e 5 estilos modulares de cabelo (`SM_Fut_Hair_0`..`4`) sobre o esqueleto `SK_Mannequin` em centímetros nativos (`1:1`), com faces humanas, olhos via máscara de íris (`M_FutEye`), pele SSS (`MI_Fut_Skin`), uniformes dupla-face com numeração na frente e costas via atlas (`M_FutKit`, `T_Fut_Digits`), calções, meiões e chuteiras. Bola ajustada para raio de `24 cm` (`0.48` de escala em `AFutBall` / `AFutMatch`).
* **Animações específicas de futebol (`Tools/Players/generate_animations.py`, `UFutAnimInstance`)**: 15 clipes `AS_Fut_*` (`Idle`, `Walk_Fwd`, `Jog_Fwd/Bwd/Left/Right`, `Sprint_Fwd`, `Dribble_Fwd`, `Jump`, `Kick_Charge`, `Kick_Strike`, `Volley`, `Slide`, `Fall`, `Guard`) e BlendSpace `BS_Fut_Locomotion` integrados ao grafo nativo com IK de pé no solo e contato na bola.
* **Áudio (`Fut.Audio`)**: Aprovado em mixer WASAPI ativo (`Alto-falantes (PlayStation Link Adapter)`), 6/6 assets carregados (`S_Crowd` em loop), `mixerClock=0.832->1.045`.
* **Controle físico (`Fut.Gamepad`)**: Corrigidos zona morta analógica (`0.18`), mira pelo stick direito em `AFutPlayerController`/`AOrbitalFocusCameraRig`, bloqueio de foco acidental no cursor via gatilho direito, ocultação de retícula do mouse quando em gamepad e mapeamento de pausa/retomada (`Gamepad_Special_Right`) via Enhanced Input com `bTriggerWhenPaused=true`. Aprovado por injeção simulada de eventos (`hardwareAttached=0`, sem controle físico USB/Bluetooth conectado nesta máquina durante a verificação).
* **Multiplayer LAN UDP (`Fut.NetHost` / `Fut.NetClient`)**: Seleção automática de IPv4 LAN privado (`192.168.0.7:7777`) antes de interfaces virtuais/VPN, replicação completa dos campos customizados (`bCustom`, `ShirtNumber`, `SkinIndex`, `HairStyle`, `HairColor`), preservação do time balanceado inicial em `ClientRoom` e sincronização de arena (`OnRep_Rules`). Validado com dois processos separados conectados via UDP porta `7777` em `192.168.0.7` (`FutNetHost PASS p0=#10 p1=#07 p1Vel=780.0`, `FutNetClient PASS host=#10 client=#07 neon=1`). Limite: validado entre dois processos locais via IP de LAN; conexão a partir de um segundo computador físico na mesma rede não foi executada por haver apenas esta máquina na sessão.
* **Empacotamento standalone (`Dist/Windows/fut4fun.exe`)**: Corrigida colisão de propriedade `Frame` em `UFutMenuWidget`/`WBP_FutMenuWidget`, compilado `fut4fun Win64 Shipping`, cozidos `781` pacotes em IoStore (`248,03 MiB`) via `RunUAT.bat BuildCookRun` e verificado lançamento funcional de `fut4fun-Win64-Shipping.exe`.

Referências adicionais em [inventário Godot](MIGRATION_SPEC.md) e [contratos C++](CONTRACTS.md).



