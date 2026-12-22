# MediaDownloader

Aplicație desktop rapidă și ușor de folosit (scrisă în **C++20 + Qt 6**) pentru descărcarea videoclipurilor și a sunetului de pe **YouTube, Facebook, Instagram, TikTok** și peste 1.000 de alte platforme.

Fișierele sunt salvate în formate **universale** (**MP4** cu H.264 / `yuv420p` / AAC și **MP3** cu `libmp3lame` + copertă și metadate), astfel încât să se deschidă fără probleme pe Windows, macOS, Linux, Android, iPhone, WhatsApp sau televizoare smart.

## Funcționalități
- **Format universal:** Video MP4 (`Cea mai bună`, `1080p`, `720p`, `480p`) și Audio MP3 (`128`, `192`, `320 kbps`) cu copertă inclusă.
- **Tăiere secvență (Start → Finish):** descarcă doar fragmentul dorit, procesat 100% local cu FFmpeg.
- **Coadă de descărcări (`+ Coadă`):** adaugă mai multe linkuri și se descarcă automat pe rând.
- **Playlist & Subtitrări:** suport pentru playlist-uri întregi și subtitrări `RO/EN` la MP4.
- **Suport `cookies.txt` (opțional):** pentru videoclipuri private sau cu restricții.
- **Instalare automată a dependențelor:** dacă lipsesc `yt-dlp.exe` sau `ffmpeg.exe`, aplicația le descarcă automat în `%APPDATA%\MediaDownloader\bin\`.
- **Light / Dark mode:** interfață modernă în stil Apple / One UI verde.
- **Actualizare rapidă:** buton *Actualizează motorul* (`yt-dlp -U`) și verificare automată a versiunilor noi pe GitHub Releases.

## Instalare (Windows 10 / 11)
1. Intră în pagina [Releases](https://github.com/luncag23/media-downloader/releases/latest).
2. Descarcă **`MediaDownloader-Setup.exe`** (sau **`MediaDownloader-win64-portable.zip`** pentru varianta portabilă).
3. Rulează installerul — nu este nevoie de Python, Visual Studio sau instalări manuale.

> **Notă Windows SmartScreen:** fiind o aplicație open-source nesemnată cu certificat comercial, Windows poate afișa avertismentul *„Windows protected your PC”*. Apasă **More info → Run anyway**.

## Compilare din surse (Windows)
Cerințe: Visual Studio 2022 (*Desktop development with C++* + *CMake*), **Qt 6 (MSVC 2022 64-bit)**.

```powershell
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="C:/Qt/6.12.1/msvc2022_64"
cmake --build build --config Release
