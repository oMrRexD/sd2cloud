# SD2Cloud v2.2

**Manage and back up your PS2 memory cards, right on the console.**

### What's new in 2.2
- **Templates for OPL VMCs (#3).** **Tools > Templates** now covers OPL's virtual memory cards (`.bin`) just like Game ID cards — ideal for shared saves such as your network configuration (`BWNETCNF`):
  - **Apply template > All OPL VMCs** applies missing template saves to every OPL VMC in batch.
  - **Apply template > Update existing saves** now lets you choose **All game cards**, **All OPL VMCs**, or **Select cards** to overwrite only outdated copies of a template's saves without touching other saves.
  - The default template checks on startup, auto-apply after a game via IGR (including without an sd2psx), and new VMCs created in SD2Cloud now cover OPL VMCs as well.
  - Thanks to @carl0sjt for the suggestion.
- **Video mode selection (#4).** New **Settings > Video mode** option (and `[general] video` in `sd2cloud.ini`) with **Automatic** (console region), **NTSC (480i)**, **PAL (576i)**, and **480p** (progressive). PAL users can now force NTSC (640x448 @ 60 Hz) or 480p so text is no longer squished vertically. Switching modes applies immediately and asks for confirmation within 10 seconds, reverting automatically if the display loses sync or you don't confirm. The background also fills the full 512-line height in PAL.
  - Thanks to @rykotxet for reporting this and testing on a PAL PS2.
- **Beta update check.** On beta builds, **Check for updates** now shows the installed beta commit (for example, `v2.2 beta ...`) instead of only the base version when already up to date.

To update, use Settings > Updates > Check for updates, or extract the new zip over your installation (your settings are kept).

SD2Cloud runs on the PS2 itself and works with the memory cards on the microSD of sd2psx-family devices (the MMCE; sd2psXtd firmware: sd2psx, PSXMemCard, PSXMemCard Gen2, PicoMemcard+/Zero) and of the MemCard PRO2, and with regular Memory Cards. No PC required.

### Cloud sync
- Syncs your memory cards with Google Drive, on demand or automatically every time you exit a game with IGR. Only the cards that changed are uploaded.
- Backups are the sd2psx's own `.mcd` or, if you choose so in the settings, a `.ps2`, the format PCSX2 uses.
- One-time Google account link with a code or a QR code; SD2Cloud can only access the files it creates.
- Keeps the backups in folders by device, game and card, and browses them from the Files tab.
- Keeps 10 backups per card by default; the oldest is removed only after the new backup is verified (SHA-256).
- Restores any backup from Drive, verified before and after writing; a changed card is synced first, so nothing is lost.
- Optionally uploads each changed save by itself, with its versions.
- The first setup offers to turn on automatic sync: it says how much space the SAS package takes on the memory card, installs it once you agree and shows the path to set in OPL. The package can be uninstalled in the settings.

### Memory card manager
- Shows the saved data of each card the way the PS2 browser does, with animated 3D icons.
- Copies (several saves at once, marked by holding X over them), moves and deletes saved data between cards, replacing a save of the same folder when you say so, and uploads a single item to Drive as a .psu file.
- Optional safety copies of cards and saves, before they are deleted or changed, put back from Tools.
- Keeps saves off the cards in the Library, by game, with no size limit.
- Creates, resizes, renames, checks and deletes cards, and converts a card to Game ID (each game's saves on its own card).
- Copies a whole card, as a `.zip` with the `.mcd` or the `.ps2` inside, to a folder of the MMCE, a USB drive, the internal HDD or an MX4SIO.
- Organizes the cards in tabs: numbered cards and your own folders, game (Game ID) cards in folders named after each game, boot cards, the OPL's VMCs and the Library.
- Marks the card the sd2psx is using and can make it take another one.
- Imports `.psu` files into any card and exports any item of a card as a `.psu` (the Files tab).
- Manages the regular Memory Cards in the console's slots (the Files tab), uploads them whole to Drive and restores them.
- Keeps templates: sets of saves (such as `BWNETCNF`) to put into cards and OPL VMCs in batch (Tools, on SELECT).
- Shows every game card's saves on one screen, sorted by date or by name.

### Also
- Every operation that uploads, writes or deletes data asks for confirmation; uploads can be cancelled with the Circle button.
- Settings on START, in pages: sync all cards; Google Drive (account, backups per card, backup format, backup by save, Library on Drive); automatic sync (on or off, the SAS package, the IGR path); cards (device, new card size, OPL VMC folders, safety copies); updates (check, channel); language; video mode (Automatic, NTSC, PAL, 480p); and About. Changes are saved to `SD2Cloud/sd2cloud.ini`.
- Returns to OPL on the MMCE, a memory card, USB, MX4SIO or the internal HDD (exFAT or APA), loading only the drivers of that device; after IGR it can also turn the console off.
- Built-in updates, verified against the SHA-256 published on GitHub.
- Interface inspired by the PlayStation BB Navigator, with sound effects.
- English, Portuguese, Spanish, Russian, Ukrainian and Japanese.

**Installation:** extract `SD2Cloud-v2.2.zip` to the root of the sd2psx microSD and open SD2Cloud from the OPL Apps tab. With no sd2psx, extract it to a USB drive, an MX4SIO or the internal HDD instead. See README.txt for details. Extracting the zip over an installation keeps your settings; `Extras/sd2cloud.example.ini` explains every setting.

The full list of changes since 2.1: https://github.com/oMrRexD/sd2cloud/compare/v2.1...v2.2

---

**Gerencie e proteja os cartões de memória do seu PS2, direto no console.**

**Novidades da 2.2**
- **Templates para VMCs do OPL (#3):** **Ferramentas > Templates** agora cobre também os VMCs do OPL (`.bin`), do mesmo jeito que os cartões Game ID — ideal para saves compartilhados como a configuração de rede (`BWNETCNF`):
  - **Aplicar template > Todos os VMCs do OPL** aplica em lote os saves que faltam em todos os VMCs do OPL.
  - **Aplicar template > Atualizar saves existentes** agora deixa escolher **Todos os cartões de jogo**, **Todos os VMCs do OPL** ou **Selecionar cartões** para substituir apenas versões antigas dos saves do template, sem mexer nos outros saves.
  - As verificações do template padrão na abertura, a aplicação automática no IGR (inclusive sem sd2psx) e os novos VMCs criados no SD2Cloud agora também incluem VMCs do OPL.
  - Obrigado a @carl0sjt pela sugestão.
- **Modo de vídeo (#4):** nova opção **Ajustes > Modo de vídeo** (e `[general] video` no `sd2cloud.ini`) com **Automático** (região do console), **NTSC (480i)**, **PAL (576i)** e **480p** (progressivo). Usuários de PS2 PAL agora podem forçar NTSC (640×448 @ 60 Hz) ou 480p para que o texto não fique achatado verticalmente. A troca aplica na hora com confirmação em 10 segundos e volta automaticamente ao modo anterior se a TV perder sincronismo ou você não confirmar. O fundo também passa a preencher todas as 512 linhas em PAL.
  - Obrigado a @rykotxet pelo relato e pelos testes em um PS2 PAL.
- **Verificação de atualizações na beta:** nas builds beta, **Verificar atualizações** agora mostra também o commit da beta instalada quando já está atualizada, em vez de exibir apenas a versão base.

**Como atualizar:** Ajustes > Atualizações > Verificar atualizações, ou extraia o zip novo por cima da instalação (as suas configurações são mantidas).

**Instalação:** extraia o `SD2Cloud-v2.2.zip` na raiz do microSD do sd2psx e abra o SD2Cloud pela aba Apps do OPL. Sem sd2psx, extraia num pendrive, num MX4SIO ou no HD interno. Consulte o LEIA-ME.txt para mais detalhes. O `Extras/sd2cloud.example.ini` explica cada configuração.

A lista completa de alterações desde a 2.1: https://github.com/oMrRexD/sd2cloud/compare/v2.1...v2.2
