# Fut4Fun | Especificação de migração

Origem C:\Users\deusn\OneDrive\Documentos\ChatGPT\fut4fun, Godot 4.7 GL Compatibility 0.1.10. Destino D:\games4fun\fut4fun, módulo fut4fun, API FUT4FUN_API, UE 5.9 Win64 existente. Preservar conteúdo do template. Este contrato descreve metas e referências do original. O relatório final deve registrar as diferenças observadas.

## 1. Contrato compartilhado e ordem de dependência

Em Source/fut4fun, nomes de arquivo sem prefixos de classe e com extensões .h/.cpp, salvo tipos compartilhados em FutTypes.h. Classes de jogo com prefixo Fut. Sem Autoload, InputMap declarado, CharacterBody, Area, shader ou recurso .tres de jogo. Serviços instanciados por menu.gd passam a subsistemas de GameInstance. Dados de runtime abaixo usam nomes Unreal.

| Origem | Destino proposto | Responsabilidade |
|---|---|---|
| project.godot, menu.tscn Menu:Node | AFutGameMode, AFutPlayerController | bootstrap, Enhanced Input IMC_Fut, IA_Shoot, IA_CancelFocus, traço Visibility, IFutFocusable / UFutFocusable | 
| menu.gd, sala.gd | UFutSessionSubsystem | estado EFutMode (Training, Local, Host, Client), FFutMatchSettings, FFutPlayerProfile, EFutBumpMode (All, Opponents, None), FFutPlayerInput, FFutMatchSnapshot |
| sala.gd sinais changed, failed, started, received, interrupted, redirected | FFutRoomChanged(), FFutRoomFailed(FString Reason), FFutMatchStarted(int32 Total,int32 Seat,int32 Limit), FFutPacketReceived(int32 Seat,TArray<float> Values), FFutInterrupted(), FFutRedirected(FString Code) | delegates dinâmicos multicast |
| atualizacoes.gd changed | UFutUpdateSubsystem, FFutUpdateChanged() | GitHub Releases, status, verificação |
| campo.tscn Campo:Node3D, campo.gd extends arena.gd | Gameplay/AFutMatch, Gameplay/AFutArena, Gameplay/AFutBall | simulação, placar, FFutLeaveMatch(), geometria, colisões e alvo focável |
| arena.gd athlete, campo.gd animate | Characters/AFutCharacter, Characters/UFutAnimInstance | ACharacter, movimento e animação |
| arena.gd ROSTER | FFutRosterRow : FTableRowBase, DT_Roster | Name de linha numérico, DisplayName FString, Skin, Hair, Accent FLinearColor |
| campo.gd follow | Camera/AOrbitalFocusCameraRig | alvo, retorno e acompanhamento |
| menu.gd, mira.gd, campo.gd CanvasLayer | UI/AFutHUD, UI/UFutMenuWidget, UI/UFutMatchWidget | fluxo EFutMenuPage, mira, indicadores, mensagens |
| audio.cfg, mouse.cfg, elenco.cfg | Systems/UFutSaveGame | volume, confinamento, elenco P1/P2, identidade e campo |
| torcida.gd, impactos.gd, gerar_torcida.gd | Gameplay/AFutCrowd, Systems/UFutAudioSubsystem | arquibancada, comemoração, impactos de chute e trave |
| Atualizador.cs, compilar-atualizador.ps1, Atualizador.bin | ferramenta externa Windows, UFutUpdateSubsystem | verificação e instalação compatível com distribuição UE |

1. Fundação define módulo, targets e configuração, tipos, interfaces, eventos, subsistemas, modo e controle. Publicar assinaturas, caminhos de assets e ponto de integração antes da fase paralela. Contratos concretos da fundação têm precedência. Evitar includes circulares entre áreas e preservar referências UObject via UPROPERTY e TObjectPtr.
2. Gameplay produz partida, estádio e personagens, UI produz widgets, áudio, Save e CSV, automação consome esses contratos para gerar assets reais pelo Editor. Usar /Game/Fut4Fun como raiz nova. Nenhuma IA adversária no original.
3. Verificar UHT, build, automação, Play In Editor, testes de paridade e acabamento. Registrar separadamente código, binários gerados, validação visual, rede e publicação.

## 2. Personagens, cenário e conteúdo

arena.gd constrói campo, linhas, gols, placas, arquibancada, luzes e bola com primitivas. Campos Clássico e Noite neon. Uniformes Azul #2086ff e Coral #ff4938. Body contém Torso, LegL/R com Knee e braços ArmL/R sob Torso. Elipsoides, juntas e adornos próprios por índice. Ordem fixa de ROSTER em arena.gd linhas 145–158 com hex de pele, cabelo e detalhe para Davi, Theo, Luna, Bento, Yumi, Ravi, Mel, Nico, Lia, Caio, Sol, Ivo. Sem skeleton ou clipes importáveis. Corrida suavizada a 9/s, passada senoidal 15,5 × fração de corrida × velocidade/780, tronco inclina, pernas e braços alternam. Preparação, balanço direito, recuperação, salto, queda e carrinho têm poses procedurais.

Usar /Game/Characters/Mannequins/Meshes/SKM_Manny_Simple e SKM_Quinn_Simple disponíveis, permitir troca de mesh/AnimBP e retarget MetaHuman. Expor velocidade, direção, fase de ação, IK de pés, deslocamento de pelve, BlendSpace e inertialização. Gráficos de materiais derivados das cores procedurais, pele SSS, olhos, cabelo e tecido com parâmetros próprios. Lumen, VSM e pós-processamento. Os dois .res são áudio binário de torcida sintetizado offline por gerar_torcida.gd. Exportar áudio real ou ressintetizar, sem renomear binários. impactos.gd sintetiza efeitos no runtime.

## 3. Fluxos e controles

Menu inicial com fundo 3D FOV 42, modelos animados, resolução base 1280×800, canvas escalado, janela 1152×720. Alternar Clássico 5, rápida 3 ou ouro 1. Jogar treino solo sem limite, 1×1 mesmo teclado, criar sala via Cloudflare ou rede local com seleção de endereço, entrar por convite, Vestiário (prévia, abas próprio/P2 e confirmar), Configurações (volume, prender cursor, campo), Atualizações (status, verificar, abrir versão, instalar quando elegível), sair. Lobby com cópia de convite, equipe, nomes, visual, campo, colisão, transferência de anfitrião, começar, sair, retorno após partida, reconexão por redirecionamento e página Encerrando com convite temporário. Tratar falha de conexão, interrupção e cancelamento. HUD com placar, energia, força, dicas, recarga, mira, pausa, gol, vitória, estatísticas de gols/chutes/defesas e retorno. Manter navegação por mouse e incluir foco por teclado e controle, blur, sons e curvas UMG.

WASD relativo à visão, Shift acelera, botão esquerdo carrega, Ctrl na soltura eleva, direito carrinho, Espaço salto. P2 usa setas, Enter na direção do corpo, numérico 0, decimal e 1. Q alterna Bola/Jogador, F2 alterna confinamento persistente, M torcida, R reinício local ou anfitrião após fim, F1 retorno, Esc pausa local sem foco. Limpar entradas ao perder foco.

### Câmera e seleção

campo.gd linhas 235–298, 478–529, 577–618. Godot não seleciona collider algum. Clique esquerdo em qualquer ponto válido inicia carga inclusive clique curto. Cursor absoluto ao arrastar, mira no plano horizontal pelo centro da bola com fallback para frente a até 5 cm. Soltar memoriza direção e Ctrl antes da física. Ignorar durante pausa, gol, fim, queda ou carrinho. Retículo só enquanto pressionado e bola à frente.

FOV Godot 66° vertical, converter para horizontal segundo aspecto. Alvo base no jogador ao nível do solo. Zoom smoothstep entre 100 e 600 cm de separação plana. Mira durante pressão, soltura e preparação. Interpolar peso e ponteiro normalizado limitado a ±1 com 1−exp(−10dt). Giro com 1−exp(−9dt) limitado a 5,5 rad/s, desvio horizontal −0,43 rad por unidade do ponteiro, posição com 1−exp(−14dt). Modo Jogador aponta para ataque com recuo 620, altura 540, lateral 120, olha 450 à frente e 90 acima. Modo Bola segue direção da bola além de 280, prioriza gol ao mirar abaixo de 450. Peso de foco = mira × (1−zoom). Recuo 390→590, altura 960→570, lateral 175→0, convergindo em foco para 580/710/275. Olhar 440→460 à frente convergindo a 700 e 55 acima. Ambos descontam 190 × ponteiro vertical da distância à frente.

Extensão aprovada no Started de IA_Shoot traçar contra bola focável e manter carga simultânea. Soltar ainda chuta. Esc primeiro desfoca, só depois pausa local. Interpolar do POV atual em toda troca, cancelamento ou perda do ator, com SpringArm lag de posição e rotação, ease ajustável, FOV e foco DOF contínuos. Testar redirecionamento antes da chegada e retorno com alvo móvel. Proibido corte seco.

## 4. Física e rede

Adotar (X,Y,Z) UE = (x,z,y) Godot ×100 para comprimentos, velocidades, aceleração e forças lineares com mesma massa. Para direções só permutar. +X aponta para o gol atacado pelo Azul, +Y para a direita desse ataque, +Z para cima. Frente local Godot −Z. Reconstruir rotação a partir da direção transformada, sem copiar Euler. Simular a 120 Hz. Campo 7200×4400 cm, raio bola 36, trave 8, largura gol 600, altura 240. Gol com |X|≥3636, |Y|<256 e Z<196, pausa 1,35 s. Gravidade bola 2600, restituição chão 0,46 acima de 150 cm/s, arrasto 620, bordas 0,78. Contato a 96, domínio a 135, chute abaixo de 158 e altura relativa −36 a 165. Carga 0,78 s, preparo 0,075, recuperação 0,36. Horizontal 700–3000 ou 700–2000 elevado, vertical 70–300 ou 500–1200. Corrida 780/1140, sprint 6 s, salto 105 em 0,64 s, queda 1,12 s, carrinho 0,60 s custa 20% e recarrega em 4,5 s. Colisão Todos, Só adversários ou Sem queda.

sala.gd prevalece sobre README antigo. 2–8 pessoas, 1–4 por equipe sem exigir igualdade. WebSocket LAN ws IPv4:porta ou wss subdomínio trycloudflare.com, fragmento com segredo de 32 hex, protocolo N. Lobby room/play, perfil, equipes, campo, colisão, eleição e transferência com redirecionamento por 180 s. Host autoritativo, snapshot 30 Hz. Entrada float32 em ordem moveX, moveZ, pressionado, potência, miraX, miraZ, alto, sprint, carrinho, salto. Estado bola xyz, placares, pausa, fim, id de impacto, velocidade de impacto, travessão, depois 19 floats por atleta x,z,yaw,corrida,queda,cooldown,potência,carga,preparo,pendente,energia,ritmo,cansaço,carrinho,recarga,y,chutes,defesas,gols. Converter unidades na fronteira se preservar protocolo. Testar limites, perda de conexão e validação das mensagens. Replicação nativa UE requer clientes UE e transporte próprio para substituir túnel WebSocket.

Atualizações consultam joaopedrolacerda/fut4fun, selecionam Fut4Fun-Windows.zip com tamanho e SHA256. Utilitário C# substitui apenas Fut4Fun.exe e reverte sem confirmação de versão. Não aplicar pacote Godot sobre Unreal. Exigir distribuição UE compatível antes de permitir instalação.

## 5. Inventário reproduzível

Arquivos diretamente na raiz são canônicos. .local/pacote e .local/rehearsal são cópias divergentes, .local contém também testes, capturas PNG/WAV, configurações privadas do editor e ferramentas. Único .tres é EditorSettings. .godot é cache, dist e ZIPs são distribuições. Nenhum .gdshader. Testes de referência teste.gd (física, câmera e ações), teste_menu.gd, teste_lobby.gd, teste_sala.gd e teste_atualizacoes.gd. Índice abaixo registra nomes relativos e bytes sem copiar conteúdo privado ou caches.

~~~text
.gitignore 43
arena.gd 11378
arena.gd.uid 20
arquibancada.res 882419
atualizacoes.gd 9438
atualizacoes.gd.uid 20
Atualizador.bin 7168
Atualizador.cs 5008
campo.gd 36647
campo.gd.uid 19
campo.tscn 159
comemoracao.res 353195
compilar-atualizador.ps1 375
export_presets.cfg 588
Fut4Fun-amigos.zip 1198076
Fut4Fun-Windows.zip 39367830
gerar_torcida.gd 2838
gerar_torcida.gd.uid 19
impactos.gd 1676
impactos.gd.uid 20
Jogar.bat 225
LEIA-ME.txt 3949
menu.gd 26462
menu.gd.uid 18
menu.tscn 148
mira.gd 1002
mira.gd.uid 20
project.godot 914
PUBLICAR.md 1460
README.md 2570
sala.gd 15897
sala.gd.uid 19
teste_atualizacoes.gd 2644
teste_atualizacoes.gd.uid 19
teste_lobby.gd 3127
teste_lobby.gd.uid 20
teste_menu.gd 1609
teste_menu.gd.uid 20
teste_sala.gd 3254
teste_sala.gd.uid 20
teste.gd 11028
teste.gd.uid 19
torcida.gd 3902
torcida.gd.uid 20
.local\.gdignore 0
.local\audio.gd 127
.local\aviso.gd 284
.local\aviso.wav 12844
.local\aviso00000000.png 276460
.local\aviso00000001.png 276657
.local\campo.wav 12844
.local\campo00000000.png 233480
.local\campo00000001.png 233480
.local\carrinho.gd 309
.local\carrinho.wav 12844
.local\carrinho00000000.png 260347
.local\carrinho00000001.png 260361
.local\central.bin 65536
.local\check-update.ps1 2184
.local\check012.gd 821
.local\check013.gd 821
.local\chute.wav 12844
.local\chute00000000.png 397104
.local\chute00000001.png 397104
.local\elenco.gd 1062
.local\elenco.wav 12844
.local\elenco00000000.png 314272
.local\elenco00000001.png 314272
.local\frame.wav 12844
.local\frame00000000.png 265208
.local\frame00000001.png 265208
.local\gol.wav 352844
.local\impactos.wav 67244
.local\licenses.gd 526
.local\lobby.gd 390
.local\lobby.wav 12844
.local\lobby00000000.png 260119
.local\lobby00000001.png 260385
.local\menu.wav 12844
.local\menu00000000.png 261402
.local\menu00000001.png 261608
.local\mira.wav 12844
.local\mira00000000.png 301735
.local\mira00000001.png 301735
.local\mouse.gd 757
.local\noite.gd 272
.local\noite.wav 12844
.local\noite00000000.png 293173
.local\noite00000001.png 293281
.local\partida.gd 1253
.local\preview.gd 460
.local\public012.zip 40521627
.local\public013.zip 40527315
.local\queda.gd 496
.local\queda.wav 12844
.local\queda00000000.png 314256
.local\queda00000001.png 314810
.local\release-notes.md 898
.local\release-publicada.zip 40512553
.local\sons.gd 346
.local\sprint.gd 216
.local\sprint.wav 12844
.local\sprint00000000.png 299728
.local\sprint00000001.png 299484
.local\tdebug.gd 8715
.local\template.bin 37891331
.local\teste_tunel.gd 1806
.local\torcida.wav 12844
.local\torcida00000000.png 303897
.local\torcida00000001.png 297718
.local\v012.md 807
.local\v013.md 688
.local\vestiario.gd 190
.local\vestiario.wav 12844
.local\vestiario00000000.png 270879
.local\vestiario00000001.png 271343
.local\visao.wav 12844
.local\visao00000000.png 262830
.local\visao00000001.png 262830
.local\windows_release_x86_64.exe 109268480
.local\Godot\editor_settings-4.7.tres 17729
.local\Godot\app_userdata\Fut4Fun\elenco.cfg 57
.local\Godot\app_userdata\Fut4Fun\mouse.cfg 23
.local\Godot\app_userdata\Fut4Fun\logs\godot.log 130
.local\Godot\app_userdata\Fut4Fun\logs\godot2026-12-13T21.19.32.log 232
.local\Godot\app_userdata\Fut4Fun\logs\godot2026-12-13T21.19.34.log 150
.local\Godot\app_userdata\Fut4Fun\logs\godot2026-12-13T21.19.40.log 191
.local\Godot\app_userdata\Fut4Fun\logs\godot2026-12-13T21.19.42.log 128
.local\Godot\app_userdata\Fut4Fun\shader_cache\CanvasShaderGLES3\ff68abc40b9be92ad86010aba4ad4e1ac18a44e48df82618fa2f5985fea60199\6bb7c9a2fd1c4a8fa77cb96555b9b4a720209981.cache 89167
.local\Godot\app_userdata\Fut4Fun\shader_cache\CopyShaderGLES3\aac7e9ffce48a14868a320c0b250ccbfd21e06815db5a1beeecb741424d806d7\6bb7c9a2fd1c4a8fa77cb96555b9b4a720209981.cache 149666
.local\Godot\app_userdata\Fut4Fun\shader_cache\FeedShaderGLES3\a43c6dc4b1911d2cb4271d1a1f48e77dc1cc83e461ff1b51781ee9128ef38a6c\6bb7c9a2fd1c4a8fa77cb96555b9b4a720209981.cache 8733
.local\Godot\app_userdata\Fut4Fun\shader_cache\PostShaderGLES3\8b5bd44a1e60e53ee5ff155991fc2015586bf77eff6fe7a2e05e9598b542274f\6bb7c9a2fd1c4a8fa77cb96555b9b4a720209981.cache 27096
.local\Godot\app_userdata\Fut4Fun\shader_cache\SceneShaderGLES3\56a287fea16cd61da8639167f2b56dd7a055879f035ec67f44fbf6dbc278dbad\46256a5e5dd61baf8b9c471f97388e1b26f8f4d7.cache 806341
.local\Godot\app_userdata\Fut4Fun\shader_cache\SceneShaderGLES3\56a287fea16cd61da8639167f2b56dd7a055879f035ec67f44fbf6dbc278dbad\6bb7c9a2fd1c4a8fa77cb96555b9b4a720209981.cache 917388
.local\Godot\app_userdata\Fut4Fun\shader_cache\SceneShaderGLES3\56a287fea16cd61da8639167f2b56dd7a055879f035ec67f44fbf6dbc278dbad\77047cd41f429f33ceff24e890e174f5465e755e.cache 970002
.local\Godot\app_userdata\Fut4Fun\shader_cache\SceneShaderGLES3\56a287fea16cd61da8639167f2b56dd7a055879f035ec67f44fbf6dbc278dbad\d37a3a78af598c70323165c4d82d58d66fb3f007.cache 1220217
.local\Godot\app_userdata\Fut4Fun\shader_cache\SceneShaderGLES3\56a287fea16cd61da8639167f2b56dd7a055879f035ec67f44fbf6dbc278dbad\f2e328ac8a780a17a0c65e242b0c8bc4fc063f03.cache 1197867
.local\pacote\arena.gd 10039
.local\pacote\arquibancada.res 882419
.local\pacote\atualizacoes.gd 9053
.local\pacote\Atualizador.bin 7168
.local\pacote\Atualizador.cs 5008
.local\pacote\campo.gd 31329
.local\pacote\campo.tscn 159
.local\pacote\comemoracao.res 353195
.local\pacote\compilar-atualizador.ps1 375
.local\pacote\export_presets.cfg 588
.local\pacote\impactos.gd 1676
.local\pacote\Jogar.bat 225
.local\pacote\LEIA-ME.txt 3949
.local\pacote\menu.gd 16956
.local\pacote\menu.tscn 148
.local\pacote\mira.gd 1002
.local\pacote\project.godot 913
.local\pacote\PUBLICAR.md 1460
.local\pacote\sala.gd 10645
.local\pacote\torcida.gd 3902
.local\rehearsal\arena.gd 10039
.local\rehearsal\arena.gd.uid 20
.local\rehearsal\arquibancada.res 882419
.local\rehearsal\atualizacoes.gd 9053
.local\rehearsal\atualizacoes.gd.uid 20
.local\rehearsal\Atualizador.bin 7168
.local\rehearsal\campo.gd 21624
.local\rehearsal\campo.gd.uid 20
.local\rehearsal\campo.tscn 159
.local\rehearsal\comemoracao.res 353195
.local\rehearsal\export_presets.cfg 635
.local\rehearsal\impactos.gd 1676
.local\rehearsal\impactos.gd.uid 20
.local\rehearsal\menu.gd 12522
.local\rehearsal\menu.gd.uid 19
.local\rehearsal\menu.tscn 148
.local\rehearsal\mira.gd 1002
.local\rehearsal\mira.gd.uid 20
.local\rehearsal\project.godot 914
.local\rehearsal\sala.gd 8256
.local\rehearsal\sala.gd.uid 20
.local\rehearsal\torcida.gd 3902
.local\rehearsal\torcida.gd.uid 20
.local\rehearsal\.godot\.gdignore 1
.local\rehearsal\.godot\global_script_class_cache.cfg 8
.local\rehearsal\.godot\uid_cache.bin 221
.local\rehearsal\.godot\editor\export-21adc79abafad375811c5ec418f7295b-campo.scn-folding-e391be84b6b05dc251066b29f80ff315.cfg 49
.local\rehearsal\.godot\editor\export-a4951207776b25ee5c8b2b05c1463587-menu.scn-folding-d4c1e66b6581dc342140af7aef22f3c6.cfg 49
.local\rehearsal\.godot\editor\filesystem_cache10 1138
.local\rehearsal\.godot\editor\project_metadata.cfg 120
.local\rehearsal\.godot\exported\133200997\export-21adc79abafad375811c5ec418f7295b-campo.scn 671
.local\rehearsal\.godot\exported\133200997\export-a4951207776b25ee5c8b2b05c1463587-menu.scn 667
.local\rehearsal\.godot\exported\133200997\file_cache 290
.local\rehearsal\dist\Fut4Fun.exe 110584648
.local\trial-bad\Fut4Fun.exe 110584648
.local\trial-bad\test.log 1959
.local\trial-rollback\Fut4Fun.exe 110584648
.local\trial-rollback\test.log 1798
.local\trial-rollback\fut-update-31b5dcec8d404acdcc6ec2b3\Atualizador.exe 7168
.local\trial-rollback\fut-update-31b5dcec8d404acdcc6ec2b3\erro 28
.local\trial-rollback\fut-update-31b5dcec8d404acdcc6ec2b3\esperado 5
.local\trial-rollback\fut-update-31b5dcec8d404acdcc6ec2b3\instalar 2
.local\trial-rollback\fut-update-31b5dcec8d404acdcc6ec2b3\pacote.zip 40512553
.local\trial-rollback\fut-update-31b5dcec8d404acdcc6ec2b3\pronto 2
.local\trial-success\Fut4Fun.exe 110583784
.local\trial-success\test.log 1798
.local\windows\build-test.log 3897
.local\windows\Fut4Fun.exe 110599720
.local\windows\LEIA-ME.txt 3855
.local\windows\LICENCAS.txt 91764
.local\windows\updates-test.log 3999
dist\Fut4Fun.exe 110618552
dist\LEIA-ME.txt 3855
dist\LICENCAS.txt 91764
~~~
