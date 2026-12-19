# Testes do fut4fun

Antes de publicar uma versão, rode na raiz do projeto:

```powershell
.\Tools\run-tests.ps1
```

O script compila o editor e roda cada teste `Fut.*` numa instância própria do jogo. O resultado vem da linha `Fut<Nome> PASS|FAIL` do log. Os logs ficam em `Saved\Tests`. O script sai com código 1 se algo falhar. Opções:

- `-NoBuild` pula a compilação.
- `-Only Goal,Drill` roda só os testes indicados.
- `-Visual` inclui o `Fut.Visual`, que é mais lento.

| Teste | O que confere | Como roda |
|---|---|---|
| Smoke | Partida local, HUD, foco e retorno da câmera | sem tela e sem som |
| Dribble | Condução em reta, curvas, arranque e parada | sem tela e sem som |
| Goal | Comemoração, replay, recomeço, gol da vitória, melhor da partida, partida por tempo e gol de ouro | sem tela e sem som |
| Drill | Desafio Pontaria (alvo errado não conta, cinco acertos terminam) e barreira do desafio Por cima | sem tela e sem som |
| Gamepad | Zona morta, mira pelo analógico e pausa | sem tela e sem som |
| Chest | Domínio no peito, com capturas em `Saved\FutChest` | tela fora da janela |
| Audio | Os 23 sons (com as variações de chute, recepção, toque e torcida) e o mixer ativo | tela fora da janela, sem `-unattended`, que desliga o áudio |

Os testes gravam preferências e estatísticas no slot `FutTestPreferences`, nunca no save do jogador.

## Capturas para revisão visual

O `Fut.Showcase` não aprova nada sozinho. Ele salva telas em `Saved\FutShowcase` para uma pessoa conferir: menus, comemoração, replay, placar final e, com `drill`, os três desafios.

```powershell
& "$HOME\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "$PWD\fut4fun.uproject" -game /Engine/Maps/Entry "-ExecCmds=Fut.Showcase" -windowed -ResX=1280 -ResY=720 -RenderOffscreen -nosound -unattended -stdout
```

## Rede

`Fut.NetHost` e `Fut.NetClient` rodam em dois processos. O argumento `-FutNoTunnel` faz o anfitrião criar só o convite de rede local, sem abrir túnel na Cloudflare. Os dois precisam de renderização: com `-nullrhi` os atletas não chegam ao cliente. Abra primeiro o anfitrião e, quando o convite aparecer em `Saved\FutNet\invite.txt`, abra o cliente:

```powershell
& "$HOME\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "$PWD\fut4fun.uproject" -game /Engine/Maps/Entry -ExecCmds=Fut.NetHost -FutNoTunnel -windowed -ResX=640 -ResY=360 -RenderOffscreen -nosound -unattended -stdout
```

```powershell
& "$HOME\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "$PWD\fut4fun.uproject" -game /Engine/Maps/Entry "-ExecCmds=Fut.NetClient $PWD\Saved\FutNet\invite.txt 127.0.0.1" -windowed -ResX=640 -ResY=360 -RenderOffscreen -nosound -unattended -stdout
```

`Fut.NetRefused <convite> [segundos] [cancel]` tenta entrar em uma sala que não existe ou recusa a entrada e só passa se o jogo voltar ao menu com uma mensagem. Com `cancel`, confere o botão Cancelar. Use `-FutPort=17777` no anfitrião para testar com outra sala aberta na 7777:

```powershell
& "$HOME\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "$PWD\fut4fun.uproject" -game /Engine/Maps/Entry "-ExecCmds=Fut.NetRefused 127.0.0.1:17999#0123456789ABCDEF0123456789ABCDEF 45" -nullrhi -nosound -unattended -stdout
```

Sempre que uma mudança mexer em RPCs, propriedades replicadas ou structs de rede, aumente `ProjectVersion` em `Config\DefaultGame.ini`. É esse número que impede versões incompatíveis de entrarem na mesma sala.

O cliente confere os perfis e, depois do gol do anfitrião, a comemoração, o replay e o aviso de sala encerrada (`FutNetGoal`).

## Sons

Os sons de chute, recepção, toque, rede, apito e "uuuh" vêm de gravações reais do Freesound com licença CC0, guardadas em `Tools\EditorMigration\Sources\Freesound` (origem de cada uma em `CREDITS.md`). `Tools\EditorMigration\make_sounds.py` recorta, limpa e coloca cada uma no estádio. Para trocar uma gravação, coloque o MP3 nessa pasta, ajuste o recorte no script, gere os WAV e importe com o editor fechado:

```powershell
& "$HOME\Epic Games\UE_5.9\Engine\Binaries\ThirdParty\Python3\3.13\Win64\python.exe" .\Tools\EditorMigration\make_sounds.py
```

```powershell
& "$HOME\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "$PWD\fut4fun.uproject" -run=pythonscript "-script=$PWD\Tools\EditorMigration\import_sounds.py" -unattended -nop4 -nosplash
```
