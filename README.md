# Remora

[![CI](https://github.com/tnemeth/remora/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/tnemeth/remora/actions/workflows/ci.yml)
[![Release](https://img.shields.io/github/v/release/tnemeth/remora?include_prereleases&label=release)](https://github.com/tnemeth/remora/releases)
[![License: GPL-2.0-or-later](https://img.shields.io/badge/license-GPL--2.0--or--later-blue)](COPYING)

Remora is a remote desktop manager for KDE Plasma 6. It supports the RDP and VNC
protocols.

- It keeps a list of servers, sorted into groups, with their settings.
- Each session opens in its own window. Several sessions can be open at the same time.
- It can connect through an SSH tunnel.
- It saves the passwords in the system wallet, never in its own files.
- It warns when a session is not encrypted, or when its server is not verified.

![Main window: the list of servers in two groups, and the details of the selected one with a preview of its session](doc/screenshots/main-window.png)

The versions 0.x are pre-releases: only the author of Remora has tried them so far.

[VISION.md](VISION.md) says what Remora wants to be, and how it differs from KRDC.
[CONTRIBUTING.md](CONTRIBUTING.md) says how to help.


## Install on Debian testing

The package is for Debian testing or unstable, on a 64-bit PC (`amd64`). It needs Qt 6.11.2,
so it does not install on Debian stable or Ubuntu 24.04.

1. Download the `.deb` file from the
   [releases page](https://github.com/tnemeth/remora/releases).
2. Run this command in the folder of the file:

   ```sh
   sudo apt install ./remora_*.deb
   ```

Remora then appears in the application menu. `man remora` describes its command line.

Debian testing changes every day. If the package no longer installs, create a new one: see
[Build and package](#build-and-package).


## Get the code

```sh
git clone https://github.com/tnemeth/remora.git
```


## Report a bug

Open an issue on [GitHub](https://github.com/tnemeth/remora/issues). Give:

- the version of Remora, and your distribution;
- the protocol, RDP or VNC, and the server you connect to, such as xrdp or TigerVNC;
- what you did, what you expected, and what happened.

When a connection fails, **Copy Details** gives the technical error. Remove the address of
your server before you publish it.

Report the bugs of Remora here, not to KDE, even if they seem to come from KRDC's code.


## Build and package

Docker is the only tool you need. Only `scripts/krdc-update.sh`, described in
[UPSTREAM.md](UPSTREAM.md#moving-to-a-newer-krdc), uses Git instead.

| Command                   | Effect                                  |
|---------------------------|-----------------------------------------|
| `scripts/image.sh`        | Builds the Docker image                 |
| `scripts/build.sh`        | Compiles the application                |
| `scripts/test.sh`         | Runs the tests                          |
| `scripts/package.sh`      | Creates the Debian package in `dist/`   |
| `scripts/manual-tests.sh` | Compiles, tests changes and packages    |
| `scripts/check.sh`        | Tests the package in a fresh container  |
| `scripts/full-check.sh`   | Does it all again before a release      |
| `scripts/analyze.sh`      | Looks for mistakes in the code          |
| `scripts/translations.sh` | Updates the files to translate          |
| `scripts/krdc-update.sh`  | Follows the changes of KRDC             |
| `scripts/run.sh`          | Runs the application from the container |
| `scripts/shell.sh`        | Opens a shell in the container          |
| `scripts/test-servers.sh` | Starts or stops the test servers        |
| `scripts/screenshots.sh`  | Makes the images of this page again     |
| `scripts/clean.sh`        | Deletes the generated files             |

`scripts/package.sh` does not run the tests, to be faster. Before giving the package to
someone, use `scripts/full-check.sh`. It updates the image, creates the package with all the
tests, then installs and removes it in a fresh container. It stops at the first problem.

GitHub does the same after each push to `main`, for each pull request and every week. It also
checks that every file has a license, with [REUSE](https://reuse.software/). The package it
creates stays for two weeks on the page of the run, in the
[Actions tab](https://github.com/tnemeth/remora/actions).

`scripts/test.sh --changed` only runs the tests whose programs changed since they last
passed. `scripts/manual-tests.sh` uses it. Without this option, all the tests run.

`scripts/analyze.sh` reads the last build with clang-tidy and clazy. Their warnings are in
`dist/analysis.log`: some are only advice.

`scripts/screenshots.sh` needs the package in `dist/`. It opens the windows without a
display, with invented servers. Run it after a change of the interface, then look at the
images in `doc/screenshots/` before committing them.

Run `scripts/image.sh` again before creating a package for another machine. This keeps the
image up to date with Debian testing.

The scripts compile four files at a time and give the container 4 GB of memory. To change
this:

```sh
JOBS=8 BUILD_MEMORY=8g scripts/build.sh
```


## Translations

The texts are in English in the code. The file `po/<language>/remora.po` holds their
translation.

| Languages                                                            | State        |
|----------------------------------------------------------------------|--------------|
| French                                                               | Reviewed     |
| German, Spanish, Italian, Portuguese, Dutch, Catalan                 | Not reviewed |
| Danish, Swedish, Norwegian, Icelandic, Finnish                       | Not reviewed |
| Estonian, Latvian, Lithuanian                                        | Not reviewed |
| Polish, Czech, Slovak, Slovenian, Hungarian, Romanian, Bulgarian     | Not reviewed |
| Croatian, Bosnian, Serbian, Macedonian, Albanian, Greek, Turkish     | Not reviewed |
| Ukrainian, Belarusian, Russian                                       | Not reviewed |
| Irish, Maltese                                                       | Not reviewed |
| Japanese, Korean, Simplified Chinese, Vietnamese, Thai, Khmer, Hindi | Not reviewed |
| Arabic, Hebrew                                                       | Not reviewed |
| Swahili, Afrikaans, Amharic                                          | Not reviewed |

"Not reviewed" means that no native speaker wrote or read the translation: it can have
mistakes. In these languages, the texts about security stay in English, such as the questions
about certificates. A wrong word there could lead to a dangerous choice. A comment marks them
in the files. KDE shows them in the second language of the user, if there is one and if it is
reviewed: for example in French, for someone who chose Arabic then French.

To review a language, correct its file, translate the texts about security, then change its
state in this table.

To update the translations:

1. After a text changes in the code, run `scripts/translations.sh`. It updates the files, and
   tells how many texts are not translated.
2. Translate them with an editor such as Lokalize. A text marked "fuzzy" had another
   version before: review it, then remove the mark.
3. Run `scripts/build.sh`, then `scripts/test.sh`. The tests fail if a French text is
   missing.

To start a new language, give its code: `scripts/translations.sh eu`.

The menu entry and the description of the application are translated in their own files,
in `data/`. The manual page has one file for each language, such as `data/remora.fr.1`.


## Test servers

Containers provide RDP and VNC servers to try Remora on:

```sh
scripts/test-servers.sh start    # builds and starts the servers
scripts/test-servers.sh status   # shows whether they are running
scripts/test-servers.sh stop     # stops and deletes them
```

| Address                 | Encryption         | Account | Password     |
|-------------------------|--------------------|---------|--------------|
| `rdp://127.0.0.1:13389` | TLS                | `alice` | `alice-test` |
| `rdp://127.0.0.1:13390` | RDP's own security | `alice` | `alice-test` |
| `vnc://127.0.0.1:15900` | none               | none    | `vnc-test`   |
| `vnc://127.0.0.1:15901` | TLS                | `alice` | `alice-test` |
| `vnc://127.0.0.1:15902` | none               | `alice` | `alice-test` |

The RDP servers also have the account `admin`, with the password `admin-test`.

Two proxies lead to the first RDP server, which they see as `rdp://127.0.0.1:3389`. Their
account is `carol`, with the password `carol-test`:

- HTTP: `127.0.0.1:13128`
- SOCKS: `127.0.0.1:11080`

A test authority signs the certificates of the TLS servers. The script copies it to
`dist/remora-test-authority.pem`. `scripts/test-servers.sh new-certificate` gives them
another certificate, unknown to this authority, until the next start.

Each server is limited to 512 MB of memory. A VNC desktop takes about 50 MB.

The first RDP server shows the folder shared by Remora in `~/thinclient_drives`. For this,
its container can mount file systems, and is less isolated than the others.

These passwords are public, so the servers only listen on the local machine. To use them
from another one, forward their ports when connecting with SSH:

```sh
ssh -L 13389:127.0.0.1:13389 -L 15900:127.0.0.1:15900 <build machine>
```

Add one `-L` option for each of the other ports you need.


## Save and load servers

Remora can save servers to a `.remora` file, with their group and settings. Use it to copy
them to another computer:

- **File > Save All Servers…** saves the whole list;
- **Server > Save to a File…** saves the selected server;
- **File > Load Servers…** adds the servers of a file to the list.

Remora warns before it loads servers that can use a folder, the microphone or the printers
of this computer, and RDP servers that do not require encryption.

The file never contains passwords. Certificates and keys are not copied either: the file
only gives their paths.

You can also write such a file by hand:

```ini
[Remora]
Format=1

[Servers][1]
Name=Accounting
Group=Office
Protocol=rdp
Host=accounting.example.org
Port=3390
Account=alice

[Servers][1][Settings]
certificateAuthority=authority.pem
```

`Group`, `Port`, `Account` and the settings are optional. A relative path starts from the
folder of the file. To find the name of a setting, change it in Remora, then save the server.

The command line can load a file, connect to a server, or both:

```sh
remora servers.remora
remora --connect Accounting
remora servers.remora --connect Accounting
remora --connect rdp://alice@192.168.1.10:3389
```

`--connect` takes the name of a server of the list, or an address. An address is a quick
connection: the server is not added to the list.

With `--connect`, only the remote desktop appears. The main window stays hidden, unless
Remora has an error to show or a question to ask. To open it, move the mouse over the thin
line at the top of the remote desktop, then click **Show Servers**. You can also run `remora`
again.

Remora runs only once. A second launch passes its command line to the first one, then exits.
If the server is already connected, `--connect` shows its window.

Servers that are already in the list with the same settings are left as they are.

To delete a server of the list, give its name:

```sh
remora --delete Accounting
```

Remora does not ask for confirmation, and keeps the passwords and the certificate of this
server. It refuses to delete a server that has an open session.


## Connect without adding a server

Click **Quick Connect** below the list of servers, then type an address such as
`rdp://alice@archive.example.org:3390`. The server is not added to the list.

![Quick Connect: the address of the server, and the security settings of the connection](doc/screenshots/quick-connect.png)

The account and the port are optional. The security settings depend on the protocol of the
address.


## Try the settings of a server

Select the server, then click **Configure…**. To compare several settings, keep this
window open:

1. Change a setting.
2. Click **Apply and Reconnect**, or **Apply and Connect** if there is no session yet.
3. Look at the result in the session window, then start again.

**Apply** only saves. Most settings are used at the next connection. **Cancel** does not
undo what is already applied.


## Use several accounts on a server

Add the server to the list once for each account:

1. Select the server, then click **Server > Duplicate**.
2. In the settings of the copy, change the account and the name.

Each entry has its own settings and its own session. If the server allows it, the sessions
of several accounts can be open at the same time.


## See the last connections to a server

The details of a server show when the last connection was, and how long it lasted.
**Show History** lists the last 100 connections: start, end, duration, and why they ended.

![Connection history of a server: a session in progress, some that ended, and an attempt that failed](doc/screenshots/history.png)

- The attempts that failed are in the list too. The automatic ones are not, as a server
  that is off for a night would fill the list.
- A server that shows another certificate than the one you had remembered has its own line,
  with what became of the new certificate: accepted or refused, by you or by the settings.
  Move the mouse over it to see the fingerprint of the certificate.
- The quick connections are not in the history.
- Your account and passwords are never in it.
- What is more than one year old is erased.

**Clear History…** erases the list of this server. **Settings > Clear All Connection
History…** does it for all the servers. Deleting a server also erases its history.

Remora can only see that a certificate has changed if you had remembered the previous one.
There is no line either when an authority vouches for the new certificate, or when a VNC
server shows an expired one.

To stop adding the connections of a server, uncheck **Record the connection history** in
its settings, page **Connection**. What is already in the history stays until you erase
it.

The history is in its own file, `~/.local/state/remorahistoryrc`, which only you can read.
It is never in the files saved from Remora.


## Session windows

Move the mouse over the thin line at the top of the remote desktop to open a bar:

![Session window: a remote desktop with the bar open at the top, and the status bar at the bottom](doc/screenshots/session.png)

- **Show Servers** opens the main window;
- **Full Screen** shows the remote desktop on the screen where the window is;
- **Zoom** enlarges or reduces the image of the remote desktop, and shows the current
  zoom;
- **Send Keys** sends keys that your computer would keep for itself, or types the text of
  the clipboard;
- **Save Screenshot…** saves the remote desktop to a PNG file, at its actual size;
- **Refresh** asks the server for the whole image again, with VNC only. Use it if a part of
  the image is wrong or out of date;
- **Share Folder…** chooses the folder of your computer that the remote desktop can use,
  with RDP only;
- **Open Files** opens the files of the server in your file manager, with VNC only;
- **Status Bar** shows or hides the status bar of all the sessions;
- **Disconnect** ends the session.

**Ctrl+Alt+Enter** enters and leaves the full screen, even while the keyboard is captured. In
full screen, the bar also shows the name of the server and can minimize the window. **Pin**
keeps it visible.

In full screen, if the remote desktop is larger than the screen, leave the mouse at an edge
of the screen to see what is beyond. This also works in a view only session. At the top,
leave the mouse beside the thin line, which opens the bar.

The buttons lose their texts when the window is too narrow. To always show only the icons,
check **Settings > Show Only Icons in the Top Bar of Sessions** in the main window.
**Show Only Icons in the Toolbar** does the same for the buttons above the settings of a
server.

The **Zoom** menu has a slider from 25 to 400 %. **Fit to Window** shows the whole remote
desktop. **Fit to Width** and **Fit to Height** fill one side of the window. Use the
scroll bar to see the rest.

Your choice is also used in full screen, but it only lasts for the session. To choose the
zoom of all the sessions, use **Zoom** on the **Display** page of the settings of the
server. The zoom never changes the resolution of the remote desktop.

On this page, choose **Window fitted to the remote desktop** to open the window at the size
of the remote desktop, with the zoom you set next to it. The window never becomes larger
than your screen: scroll bars appear if the remote desktop is too large. With Wayland, the
window is then maximized.

The window then follows the remote desktop if its size changes, until you resize the window
yourself or change the zoom. A maximized window keeps its size.

With RDP, also choose a **Resolution** that does not depend on the window. By default, the
remote desktop follows the window, which then keeps its size.

**Send Keys > Type Clipboard Text** presses the keys of each character. Use it where
pasting does not work, such as a login screen. Remora tells you how many characters could
not be typed. If your text is long, **Stop Typing** in the same menu interrupts it.

**Send Keys > Virtual Terminals**, with VNC only, switches between the desktop and the
text consoles of a Linux computer. It only helps when VNC shows the real screen of the
computer, for example with a virtual machine.

The remote desktop can read and change the files of the shared folder. Choose
**Not shared** to stop sharing it. Close the files that the remote desktop has open first.

The choice only lasts for the session, unless you check **Remember for this server**. The
box is already checked when the next sessions will share the same folder. Uncheck it to
forget this folder.

The status bar shows the protocol, the server and the resolution. "Keyboard captured" means
that all the keys go to the remote desktop. To use the shortcuts of your computer again,
press the right Ctrl key alone. The keyboard is captured again when you click the remote
desktop, or when you come back to its window.

To hide this status bar, click **Status Bar** in the bar at the top, or uncheck
**Settings > Show Status Bar in Sessions** in the main window. Full screen never shows it.


## Size and quality of a VNC desktop

With RDP, the remote desktop follows the size of the window by default. With VNC, choose
the **Zoom** on the **Display** page of the settings of the server:

- **Actual size**, the default, shows scroll bars if the remote desktop is too large. You
  can change its zoom, 100 % at first;
- **Window fitted to the remote desktop** is the same, but the window takes the size of the
  remote desktop;
- **Image scaled to the window** only enlarges or reduces the image;
- **Image fitted to the width of the window**, or to its height, fills one side;
- **Remote desktop resized to the window** makes the remote desktop follow the size of the
  window, also in full screen.

The **Zoom** menu of a session does not change this setting. **Window fitted to the remote
desktop** and **Remote desktop resized to the window** are not in this menu.

Resizing the remote desktop has effects outside Remora:

- the size changes for all the users connected to the same desktop;
- the desktop keeps its last size after the session.

Some servers do not allow it. Scroll bars then appear if needed. In a view only session,
Remora never changes the size.

The **Quality** list has three levels, from lossless to slow connections. Choose
**Custom** to set the compression and the JPEG quality yourself, with the sliders below.


## Exchange files during a VNC session

VNC cannot exchange files. The **Open Files** button uses SSH instead: it opens the files
of the server in your file manager, such as Dolphin. Copy files in both directions there.

- The server needs an SSH server that your computer can reach.
- Your computer needs the package `kio-extras`.

If the session goes through an SSH tunnel, the button uses the account and the port of the
tunnel. Otherwise, Remora asks for them the first time, then remembers them for this server.
To change them, open the settings of the server, page **Shares**.

The file manager makes its own connection. It asks for the password itself, even if you have
already given it for the tunnel. Remora never sees it.


## Choose what the remote desktop can use

The page **Shares** of the settings of a server lists what the remote desktop can use: the
clipboard, a folder, the sound, the microphone and the printers.

![Settings of a server, page Shares: clipboard, shared folder, sound, microphone and printers](doc/screenshots/shares.png)

Some of these choices need an explanation:

- **Except passwords from password managers** does not send the passwords that you copy. It
  only works with the password managers that mark them, such as KeePassXC. It is off by
  default.
- **Let the remote desktop use the microphone** is for RDP only. It is off by default.
- **Let the remote desktop use the printers** is for RDP only. It is off by default. It
  shares all the printers that this computer has when the session starts.

Printing needs a server that supports it, such as Windows. The automatic tests check that
Remora announces the printers. Printing itself has not been tried on a real server yet.


## Copy and paste with the middle button

Remora shares the clipboard (Ctrl+C, Ctrl+V) with the remote desktop. To also share the text
that you only select, open the settings of the server and check **Also share the selected
text (middle button)**. This option is off by default.

Selecting text on your computer then replaces the clipboard of the remote desktop. The result
depends on the server:

- with a TigerVNC server, select on one side and click the middle button on the other;
- with xrdp, paste the text selected on your computer with Ctrl+V. In the other direction,
  copy with Ctrl+C, then paste on your computer with the middle button.


## Close and reconnect

Closing the window of a connected session asks for confirmation. Quitting Remora asks only
once for all the sessions. **Disconnect** does not ask.

Check **Do not ask again** to hide one of these questions. To choose which ones to see
again, use **Settings > Restore Hidden Questions and Warnings**.

A bar warns about a session that is not encrypted, or whose server is not verified.
**Do Not Show Again** hides this warning for this server, or for all the servers with the
same protocol. The other warning still shows. The same menu entry brings them back.

When a connection fails or is lost, the window stays open to say why. **Reconnect** connects
again in the same window. **Show Details** gives advice and the technical error. **Copy
Details** copies them with the address of the server, without your account or password.

A short network cut, of less than about 30 seconds, does not end the session. The image
freezes, then goes on.

When an open session is lost, check **Reconnect automatically** to let Remora try again by
itself, after 5, 10, 30, then every 60 seconds. **Stop Reconnecting** stops it for this time.
The choice is remembered for this server. It is also in its settings, page **Connection**.

If the server cannot be reached any more, Remora checks every few seconds whether it is back,
then reconnects at once. This also works with an SSH tunnel, but not with an RDP gateway or a
proxy.

- Remora remembers a password that you typed without saving it, to reconnect without you. It
  only stays in memory. Remora forgets it when the window closes, or if the server refuses it.
- It asks again for the password of an RDP gateway with its own account, unless it is saved.
- It does not try again when this cannot help, such as after a refused password.
- **Disconnect** always closes the window.

With VNC, a server does not tell whether you logged out or whether it stopped. By default,
the window then closes. With **Reconnect automatically**, Remora connects again after 10
seconds, which can open a new desktop. To leave without closing the desktop, use
**Disconnect**.


## Messages from an RDP gateway

An RDP gateway can show a message before the connection, such as rules of use. Remora
connects only if you accept it. **Disconnect** refuses it and closes the window.

A gateway can also send a message during a session, for example before a restart. A bar
above the remote desktop shows the beginning of it.

With **Reconnect automatically**, Remora remembers that you accepted a message until the
window closes. It asks again if the text changes.

The automatic tests check these messages without a gateway. They have not been tried with a
real one yet.


## Proxy that asks for a password

RDP can go through an HTTP or SOCKS proxy: **Connect through a proxy server**, on the
**Connection** page of the settings of the server. If the proxy asks for a password, enter
your account there. Remora asks for the password when connecting, and can save it.

- The account and its password reach the proxy without encryption. Do not use a password
  that also protects something else. The remote session itself stays encrypted.
- An HTTP proxy must accept the Basic method. Remora does not support the others, such as
  NTLM or Kerberos.
- If the proxy refuses the password, Remora does not try it again by itself, as this could
  lock the account. It asks for another one.
- Behind a gateway that uses RPC, Remora cannot tell why a proxy refuses the connection.


## Client certificate with VNC

Some VNC servers ask for a certificate to prove who you are. Choose its file and the file of
its key on the **Security** page of the settings of the server, in PEM format.

If a passphrase protects the key, Remora asks for it when connecting, and can save it like a
password. The key without its passphrase only stays in memory, until the connection is made.


## Forget passwords and certificates

**Settings > Forget Passwords and Certificates…** lists what Remora has saved for each
server, to choose what to forget.

![Forget Passwords and Certificates: what Remora remembers for each server, with boxes to check](doc/screenshots/forget.png)

The command line can forget everything at once:

```sh
remora --forget-passwords      # deletes all the saved passwords
remora --forget-certificates   # deletes all the remembered certificates
```

Remora then asks again at the next connection. Both options can be used together.


## Uninstall

```sh
sudo apt purge --autoremove remora
```

This keeps your passwords, settings and cache. To delete them too, use the script of the
[source code](#get-the-code) instead. It asks before it deletes them:

```sh
scripts/uninstall.sh --data
```


## Credits

Remora's connection engine comes from [KRDC](https://invent.kde.org/network/krdc), the KDE
remote desktop client. **All credit for that code goes to its authors:**

- Urs Wolfer, developer and maintainer;
- Tony Murray, developer;
- Tim Jansen, former developer;
- Arend van Beelen jr., initial RDP backend;
- all the other KRDC contributors, listed in [UPSTREAM.md](UPSTREAM.md).

`UPSTREAM.md` also describes the imported files and the changes made for Remora.

Remora is an independent project. It is neither published nor endorsed by KDE.


## License

GPL-2.0-or-later, except for:

- the screenshots: CC-BY-SA-4.0;
- the CMake files written for Remora: BSD-2-Clause;
- the description of the application, in `data/io.github.tnemeth.remora.metainfo.xml`: MIT;
- a few KRDC files, listed in [UPSTREAM.md](UPSTREAM.md).

The text of the GPL is in `COPYING`, and all the texts are in `LICENSES/`.
