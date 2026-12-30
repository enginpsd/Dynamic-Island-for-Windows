# Dynamic Island for Windows

**English** · [Türkçe](README.tr.md)

A small island that sits at the top centre of your Windows screen. Closed, it shows the time, the day and the weather. Move the mouse over it and it opens: music and lyrics, YouTube, your apps and files, search, and live football for your team. It can also send a file to your phone with a QR code, with nothing to install on the phone.

**[Download DynamicIsland.exe](../../releases/latest/download/DynamicIsland.exe)** · Windows 10 (1809 or later) and Windows 11, 64-bit · one file, about 1 MB · no admin rights

![Today, Music, Match, Table, Search and Settings, with sample data](docs/en.png)

## Install

1. Download `DynamicIsland.exe` from the link above and open it.
2. The file is not code-signed, so Windows SmartScreen may show a warning. Choose **More info > Run anyway**.
3. Choose **Yes** to install it and start it with Windows. **No** runs it just this once.
4. Pick your league and click your team. If you don't follow football, skip this and turn the Match page off in Settings.
5. On the Today page, set your city to get the weather.

To remove it, open Windows Settings > Apps > **Dynamic Island for Windows** > Uninstall.

## Controls

| Do this | What happens |
|---|---|
| Move the mouse over the island | It opens. Move away and it closes |
| Mouse wheel | Moves between pages. In a long list it scrolls the list first |
| Icons on the right | Open that page |
| Drag the island sideways | Moves it along the top of the screen |
| Right-click | Search, Settings, color, team, refresh, quit |
| `Ctrl + Alt + Space` | Opens and closes search from anywhere |
| `Ctrl + Shift + F12` | Quits the program |
| Drop a file on the island | Puts it on the shelf |

The island hides itself while a full-screen game or video is running.

## Pages

### Today
Time, date, current weather and a 4-day forecast. The city is changed in Settings > General > City.

### Music
- Shows what Spotify is playing, with the cover, previous, pause and next. Click the bar to jump to that point. If Spotify is not playing, it shows another player such as your browser.
- **Microphone button:** lyrics that follow the song.
- **Sliders button:** master volume, plus a separate volume for each app, such as Spotify, a game or Discord.
- There is no account to connect. Spotify only has to be running on this computer.

### YouTube
- Search YouTube, or browse the home page of your account after you sign in once.
- **Find this song** searches for the track that is playing.
- Clicking a video opens it in your default browser.
- Google sometimes refuses sign-in inside embedded pages. In that case the arrow button opens YouTube in your browser.

### Apps and shelf
- **Apps:** the apps you use most, opened with one click. **Add** pins an app or folder. Right-click an app to pin, unpin or hide it.
- **Shelf:** a place to keep files for a moment. Drop a file on the island, then drag it out into another folder or program later. Files stay where they are; the shelf only remembers their location. Right-click a file to open it, show it in its folder or remove it.
- Finished downloads land on the shelf too.

### Send to phone
Get a photo, video or document onto your phone without an app, an account or a cable:

1. Drop the file on the island so it lands on the shelf.
2. Right-click it and choose **Send to phone**.
3. Scan the QR code with your phone's camera and tap **Download**.

![Send to phone in four themes](docs/send.png)

The island shows the progress and closes by itself when the file has arrived. Photos and videos also open as a preview on the phone; press and hold a photo to save it to your gallery. The QR code follows the color of your theme.

Both devices must be on the same Wi-Fi or home network. Works with iPhone and Android, one file at a time, not folders.

### Match
Four tabs at the top:
- **Match:** the next match with a countdown, and your team's last five results. During a match it shows the score, the minute and the scorers. The island opens by itself when there is a goal.
- **Games:** upcoming matches and results.
- **Table:** league table, or the Champions League.
- **Goals:** top scorers.

Right-click > **Change team** picks another team.

## Search

Press `Ctrl + Alt + Space` and type:

| Type | You get |
|---|---|
| `spotify` | Opens the app |
| `1250*3` | 3750. Enter copies it |
| `200 + 15%` | 230 |
| `100 usd` | Converts it at the daily rate |
| anything else | Searches YouTube or the web |

Use the up and down keys to choose, Enter to open and Esc to close.

## What pops up on the island

| Alert | What it does |
|---|---|
| Song, volume and battery | Shows a new song, a volume change, charging or low battery for a moment |
| Sound wave | Small bars that move with the music |
| Cover color | Tints the island with the colour of the album cover |
| Screenshot | Shows the screenshot you just took. Click to open it, or drag it into a chat or folder |
| Windows notifications | Shows the title and text. Click to open the app. Windows asks for permission the first time |
| Finished downloads | Shows the file. Click to open it; a program is shown in its folder instead of being run |

Each one can be turned off in Settings > Alerts.

## Settings

Right-click the island > **Settings**.

| Tab | What you can change |
|---|---|
| **General** | Color, size, shortcut, language, city, start with Windows |
| **Pages** | Which pages are shown, your team, and the live score on the closed island during a match |
| **Alerts** | Each alert in the table above |
| **About** | Version and updates, diagnostics, centre the island, settings folder |

**Colors:** Black, White, Team color and Liquid Glass. Team color uses the main colour of your team. Liquid Glass blurs what is behind the island and uses the most resources of the four.

![White, two team colors and Liquid Glass](docs/en-colors.png)

**Languages:** English, Turkish, German, French, Spanish, Italian, Portuguese, Russian and Azerbaijani. It follows your Windows language until you choose one.

**Updates:** it checks this page once a day and tells you when there is a new version. Nothing is downloaded until you click, and the file is checked against the SHA-256 published by GitHub before it is installed.

## If something doesn't work

| Problem | Try this |
|---|---|
| Song is not shown | Start a song in Spotify on this computer, not on your phone |
| Notifications don't appear | Windows Settings > Privacy > Notifications, and allow access |
| The shortcut does nothing | Another program may be using it. Choose another one in Settings > General > Shortcut |
| The camera doesn't read the QR code | Some older cameras can't read light codes on a dark background. Click the code to switch to classic black and white; the choice is remembered |
| The phone can't open the page after scanning | Check that both are on the same Wi-Fi, not a guest network. Windows may ask for network access the first time; allow it. If you missed it: Windows Security > Firewall > Allow an app through firewall, and tick `DynamicIsland` for the network type you use |
| No lyrics | Not every song is in the lyrics database |
| The island is in the wrong place | Settings > About > Center the island |
| Anything else | Settings > About > Diagnostics, then open an [issue](../../issues) with that text |

## Privacy

There is no account and no tracking. The program connects to the internet only for the things you see on it:

- **Weather:** the city you typed goes to Open-Meteo, or to MET Norway if that fails. Your location is not detected.
- **Lyrics:** the song title and artist go to LRCLIB, only while lyrics are on screen.
- **Football, exchange rates and updates:** plain requests to the sources listed below.
- **Notifications and Liquid Glass:** processed in memory. They are not saved or sent anywhere.
- **Send to phone:** the file goes straight from your computer to the phone over your own network. The address is random each time, serves only that one file and stops working when you close the screen. The connection is not encrypted (plain HTTP), so don't send private files over a public Wi-Fi.
- **YouTube:** cookies in your own browser are not read. If you sign in on the island, that session stays on your computer.

It does not change Windows system files. This is everything it writes:

| Place | What |
|---|---|
| `%LOCALAPPDATA%\Programs\DynamicIsland` | The program |
| `%LOCALAPPDATA%\DynamicIsland` | Settings, logos, the last 10 screenshots, YouTube session |
| `HKCU\...\CurrentVersion\Run` | Start with Windows |
| `HKCU\...\Uninstall\DynamicIsland` | Its entry in the Windows apps list |

## For developers

Plain C++17 and Win32, with no Electron or .NET. The browser engine (WebView2) runs only while the YouTube page is in use and shuts down a minute later.

Build on Linux or WSL:

    sudo apt install g++-mingw-w64-x86-64 cmake
    cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE=cmake/mingw.cmake
    cmake --build build

Add `-DISLAND_REPO=owner/repo` to enable the update check in your own build. GitHub Actions does this for you.

**Unattended:** `DynamicIsland.exe --silent` installs without any window, `DynamicIsland.exe --kaldir --silent` removes the program and its settings.

**Releasing:** raise the version in `src/app.h`, `res/app.rc` and `res/app.manifest`, then push to `main`. If that version has not been released yet, Actions builds the exe and publishes it.

**Translations:** edit `tools/ceviriler.txt`, run `python3 tools/dil-tablosu.py` to rebuild the table, then `python3 tools/sigar-mi.py` to check that the texts fit.

**Settings folder** (Settings > About > Settings folder; restart the program after a change):
- `ayar.ini`: `takim` is the ESPN team number, `lig` is the ESPN league code.
- `ek-maclar.txt`: cup matches that the source doesn't list, added by hand.
- `turnuva`: transparent PNGs that replace competition logos, for example `super-lig.png`.

## Data and licence

Weather: [Open-Meteo](https://open-meteo.com) (its free service is for non-commercial use) and [MET Norway](https://api.met.no) (CC BY 4.0). Lyrics: [LRCLIB](https://lrclib.net). Rates: [Frankfurter](https://frankfurter.dev). Football data comes from undocumented ESPN, FotMob and SofaScore addresses, and competition logos from hizliresim.com. These can change or stop without notice.

The code is under the [MIT licence](LICENSE). The font is a renamed subset of [Inter](https://rsms.me/inter) under the SIL Open Font License (`res/fonts/OFL-Inter.txt`). `WebView2Loader.dll` belongs to Microsoft (`res/WebView2-LICENSE.txt`).

This is an independent project. It is not affiliated with Apple, Microsoft, Spotify, Google, any football club or any data provider. Dynamic Island is a trademark of Apple Inc. Team names and logos belong to their owners.
