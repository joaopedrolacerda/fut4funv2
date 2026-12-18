// The page's own strings in other languages. A project replaces this file through its Build/Wasm/Template
// (or the engine adds languages here): one table per language tag, lower case, the English text as the key. The page picks
// navigator.language ("fr-ca"), then its first part ("fr"); a missing entry stays English. Keys are the exact English
// strings in index.html (data-i18n elements), wasm-play.js, wasm-gate.js and wasm-loader.js.
//   window.ueStrings.fr = { 'Downloading the game': 'Telechargement du jeu', 'Ready': 'Pret' };
// The error cards' texts are keys too (wasm-play.js errorCards, errorTitles), for example the card of a download the connection
// broke (kind 'network', UE-411928):
//   'The connection was lost.'
//   'The connection to the game server was lost while the game was downloading. Reload to continue the download.'
// A key with %s keeps it in its translation: the page fills it in after the lookup, in order (the stop card's file line,
// wasm-play.js fileProblemText: 'A file of the game is missing (or incomplete) on this site: %s. Upload it again.' gets the file's
// path and why, e.g. "MyGame/Content/Paks/pakchunk0-Wasm.ucas (HTTP 404)"; '%s of %s bytes' the bytes the host sent and the list's)
window.ueStrings = window.ueStrings || {};

// fut4fun: the page in Brazilian Portuguese for "pt-br", "pt" and any other Portuguese.
window.ueStrings.pt = {
  // Loading cover
  'Checking the browser': 'Verificando o navegador',
  'Finding the graphics card': 'Procurando a placa de vídeo',
  'Picking the settings': 'Escolhendo a qualidade',
  'Downloading the game': 'Baixando o jogo',
  'Starting the engine': 'Iniciando o jogo',
  'Loading the level': 'Abrindo o estádio',
  'Downloading...': 'Baixando...',
  'Downloading the game...': 'Baixando o jogo...',
  'Starting the engine...': 'Iniciando o jogo...',
  'Loading the level...': 'Abrindo o estádio...',
  'Loading the level... ': 'Abrindo o estádio... ',
  'Starting...': 'Iniciando...',
  'Ready': 'Pronto',
  'Ready: click to play': 'Pronto: clique para jogar',
  'Ready: preparing shaders...': 'Quase lá: preparando os gráficos...',
  'Tap to start': 'Toque para começar',
  'Click or press a key for sound': 'Clique ou aperte uma tecla para ter som',
  'Turn your phone sideways to play': 'Vire o celular de lado para jogar',
  '%s of %s bytes': '%s de %s bytes',
  // End and error cards
  'Thanks for playing': 'Valeu por jogar',
  'The game has ended.': 'O jogo terminou.',
  'Play again': 'Jogar de novo',
  'The game stopped.': 'O jogo parou.',
  'The game stopped with an error.': 'O jogo parou por causa de um erro.',
  'Reload': 'Recarregar',
  'Show details': 'Ver detalhes',
  'Download the log': 'Baixar o registro',
  'Get Chrome': 'Baixar o Chrome',
  'Copy the link for Chrome': 'Copiar o link para o Chrome',
  'Copied: paste it into Chrome': 'Copiado: cole no Chrome',
  'Open the link': 'Abrir o link',
  'Get the downloadable version': 'Baixar a versão para Windows',
  'The connection was lost.': 'A conexão caiu.',
  'The connection to the game server was lost while the game was downloading. Reload to continue the download.':
    'A conexão caiu enquanto o jogo baixava. Recarregue a página para continuar o download.',
  'The game ran out of memory in this tab. Close other tabs or programs and reload; a computer with more memory helps.':
    'Acabou a memória desta aba. Feche outras abas ou programas e recarregue a página.',
  'The graphics device stopped (the GPU driver reset or the browser took the GPU back). Reload the page to play on.':
    'A placa de vídeo parou de responder (o driver reiniciou ou o navegador pegou a placa de volta). Recarregue a página para continuar.',
  'The game files on this site do not match their list, so the game was not started. Reload the page; if this repeats, the site has an incomplete or mixed upload.':
    'Os arquivos do jogo neste site estão incompletos, então o jogo não abriu. Recarregue a página; se repetir, avise quem publicou o jogo.',
  'Some game files on this site do not match their list, so parts of the game may be missing or wrong. Reload the page later; if this repeats, tell the site.':
    'Alguns arquivos do jogo neste site estão diferentes do esperado e partes do jogo podem falhar. Recarregue a página mais tarde.',
  'A file of the game is missing (or incomplete) on this site: %s. Upload it again.': 'Falta um arquivo do jogo neste site: %s.',
  'Also missing or incomplete: %s': 'Também falta: %s',
  "The game's module is incomplete on this site: %s. Upload it again.": 'O programa do jogo está incompleto neste site: %s.',
  'The game asked a question that cannot be answered in the browser, so it ended.':
    'O jogo fez uma pergunta que o navegador não consegue responder, então ele fechou.',
  "This browser won't let the game store files here (private browsing), so saved games, settings and the game's log are kept only until this tab closes.":
    'Este navegador não deixa o jogo guardar arquivos (navegação anônima): estatísticas e configurações valem só até fechar a aba.',
  'This browser has no room to keep the game, so it downloads again on the next visit.':
    'Não há espaço no navegador para guardar o jogo, então ele vai baixar de novo na próxima visita.',
  'Seeing this in a link preview? Open the page in Safari to play.': 'Está vendo isto numa prévia de link? Abra a página no Safari para jogar.',
  // Error report
  'Send a report': 'Enviar relatório',
  'Send an error report': 'Enviar relatório de erro',
  'Send': 'Enviar',
  "Don't send": 'Não enviar',
  'Sending...': 'Enviando...',
  'Report sent': 'Relatório enviado',
  'The report could not be sent. Try again.': 'Não deu para enviar o relatório. Tente de novo.',
  'What were you doing when the game stopped? (optional)': 'O que você estava fazendo quando o jogo parou? (opcional)',
  'Your comment is sent with the report. Do not include passwords or other personal information.':
    'Seu comentário vai junto com o relatório. Não escreva senhas nem dados pessoais.',
  'Your email address': 'Seu e-mail',
  'Allow us to contact you about this report': 'Pode me contatar sobre este relatório',
};
