# Fut4Fun · Assets e acabamento visual na UE 5.9

## Execução segura

1. Compile fut4funEditor Development Win64 e feche o Editor deste projeto antes de importar. Confirme PythonScriptPlugin e EditorScriptingUtilities. Faça checkpoint do conteúdo que deseja preservar. Abra PowerShell na raiz do projeto.
2. Execute o bloco abaixo. A importação escreve em /Game/Fut4Fun e preserva assets existentes com o mesmo nome. Para a torcida, garante looping mesmo se o SoundWave já existir. Erros são agrupados no fim do log. Se uma etapa falhar, inspecione o pacote indicado antes de repetir, pois um grupo anterior pode ter sido salvo.
3. Valide a mensagem Fut4Fun migration OK no log e abra os materiais no Editor com GPU. A compilação dos materiais exige renderização habilitada. Confira o resultado visual no Editor.

~~~powershell
$engine = 'C:\Users\deusn\Epic Games\UE_5.9\Engine'
$project = (Resolve-Path .\fut4fun.uproject).Path
$script = (Resolve-Path .\Tools\EditorMigration\migrate.py).Path
& "$engine\Binaries\Win64\UnrealEditor-Cmd.exe" $project -run=pythonscript "-script=$script" -unattended -nop4 -nosplash -AllowCommandletRendering -RenderOffscreen -stdout -FullStdOutLogOutput
if ($LASTEXITCODE -ne 0) { throw "Verifique Saved\Logs antes de prosseguir" }
~~~

4. No Editor completo, execute Tools/EditorMigration/menu_layout.py com Execute Python Script para o menu com os BindWidgets Blur e MenuBody. Confira se o painel se alinha ao centro, se é possível rolar com controle e se o texto permanece legível a 720p. Use Docs/UI.md para as curvas e os estados. O HUD nativo permanece disponível. Para adotar os Widgets derivados, ajuste MenuClass e MatchClass em BP_FutHUD, HUD Class em BP_FutGameMode e o GameMode do mapa de jogo após validar.
5. Abra /Game/Fut4Fun/Data/DT_Roster e confira 12 linhas de 0 a 11. Os controles em Input/IMC_Fut ficam disponíveis para edição. O controller nativo cria seu próprio contexto em runtime e consulta outras teclas diretamente. Ao adotar o IMC editado, troque os bindings nativos correspondentes para evitar eventos duplicados. Ao empacotar, inclua /Game/Fut4Fun e as dependências dos personagens no cook.

## Origem e organização

- Sources/Audio contém seis WAV PCM de 16 bits. S_Crowd e S_Goal preservam as amostras estéreo de arquibancada.res e comemoracao.res, 22050 Hz, 10 s e 4 s. A extração confere SHA-256 antes de interpretar esses dois arquivos específicos de Godot 4.7. S_Kick e S_Post reproduzem as equações de impactos.gd com ruído determinístico de Python. S_Hover e S_Click são tons curtos originais. Regere os WAV somente se necessário.
- Sources/Textures inclui T_Neutral_ORM, máscara neutra de 8 × 8. Aceita PNG, TGA e EXR, com sufixos _N e _ORM para configurar compressão de mapas técnicos. Para importar meshes adicionais, crie Sources/Meshes e inclua FBX ou OBJ de nomes únicos. Os arquivos-fonte ficam fora de Content para evitar reimportação automática pelo diretório monitorado.
- O Godot cria modelos e roupas em código. Não há malhas humanas, fotografias, texturas de pele ou .gdshader próprios para extrair. O ponto inicial de animação é SK_Mannequin em /Game/Characters/Mannequins/Meshes. Material de pele só terá efeito em superfícies que possuam o slot de pele.

~~~powershell
& "$engine\Binaries\ThirdParty\Python3\3.13\Win64\python.exe" .\Tools\EditorMigration\export_audio.py 'C:\Users\deusn\OneDrive\Documentos\ChatGPT\fut4fun'
~~~

## Materiais e personagens

- M_FutSurface e M_FutSkin usam Albedo sRGB × Tint linear para Base Color. Normal tangent space DirectX, verde invertido ao importar origem OpenGL. ORM linear com R → AO, G × Roughness → rugosidade, B × Metallic → metálico em superfícies padrão. Metallic começa em 0. Ao usar uma textura ORM que já traga metal, coloque o multiplicador em 1. Emissive recebe Base Color × Glow. O grafo cobre as cores procedurais do Godot. Não há trecho HLSL original.
- Troque os mapas neutros nas instâncias pelos mapas do personagem com UV correspondente. MI_Skin usa SSP_FutSkin, máscara SSSMask em Opacity, rugosidade 0,49 e especular 0,35. Ajuste escala em centímetros no perfil de difusão, compare contraluz nas orelhas e testa e confira que os lábios não perdem detalhe. No fluxo Substrate nativo, associe também o mesmo perfil ao nó difuso.
- MI_Blue e MI_Coral usam as cores originais convertidas de sRGB, rugosidade 0,64 e anisotropia 0,32. Adicione normal de trama em UV repetida com escala física de 1–2 mm. Compare movimento em LOD distante para evitar cintilação. MI_Hair é a base para malha opaca com anisotropia 0,75. Oriente tangentes ao longo das fibras. Para Groom, adote o material Hair próprio e valide o binding. MI_Eye é uma base brilhante para olhos simples. Para refração, separe córnea e íris ou preserve o shader ocular do personagem realista.
- Em BP_FutCharacter atribua SkinSSS, Hair e Eyes aos materiais correspondentes. Verifique nomes de slots Skin, Hair, Eye e o uniforme em ambas as equipes. Para um novo modelo importe FBX em centímetros, Z para cima, X para frente, escala 1. No IK Retargeter confira pelvis, spine, pés e mãos com Manny e Quinn. Para MetaHuman preserve o rig facial e valide as curvas no rosto.
- Abra ABP_FutAnimInstance, configure um BlendSpace com Direction de −180 a 180 e Speed em cm/s. Use idle, trote e corrida frontal/lateral, e separe salto, carrinho, queda e preparo de chute pelas variáveis do AnimInstance. Adicione Inertialization após as transições de 0,16 s, Control Rig com PelvisZ e alvos FootLeftZ e FootRightZ, reduzindo o peso do IK no ar. Verifique se a pose de referência não aparece antes de atribuir AnimationClass. O jogo nativo instancia AFutCharacter diretamente. Para usar o BP criado, selecione a classe derivada no ponto de criação ou defina o AnimBP validado na classe nativa.

## Luz e pós-processamento

1. Confira DX12 e SM6, Lumen GI e Reflections, Mesh Distance Fields e Virtual Shadow Maps em Project Settings. Verifique as luzes já criadas por AFutArena antes de adicionar outras. No mapa de acabamento, trabalhe com apenas um sol principal e uma Sky Light. Valide sombras de contato e reflexos no gramado com jogadores em movimento.
2. Para campo diurno com iluminação em lux físicos, comece com sol a 60.000 lux, 5.600 K e elevação de 35°. Sky Atmosphere e Sky Light móvel com captura em tempo real. Em Noite neon, use refletores de área laterais a 5.000 K e MI_Neon nas faixas. Ajuste a iluminação real dos rostos com luzes diretas.
3. Use um PostProcessVolume com Infinite Extent. Ponto de partida para dia em lux físicos, EV100 mínimo 12 e máximo 15. Para noite ajuste pelo histograma de luminância da cena. Não aplique esses EVs a mapas de intensidade artística sem medir primeiro. Use Film Slope 0,88, Toe 0,55, Shoulder 0,26, Bloom 0,18 e Vignette 0,15. Desative Local Exposure exagerada e preserve os detalhes nos uniformes.
4. Reserve a distância de foco dinâmica à câmera da partida, sem override conflitante no volume global. Teste f/4–5,6 no menu e foco suave na bola sem perder a visão dos adversários. Registre a troca de alvo e o cancelamento a 30/60/120 fps. Compare a nitidez do HUD, tempo de GPU e ausência de cortes nos dois campos.

