# Code imported from KRDC

Remora's connection engine comes from [KRDC](https://invent.kde.org/network/krdc), the KDE
remote desktop client. It is in `thirdparty/krdc/`.

**All credit for that code goes to the KRDC authors.** Remora only adapts it. KRDC is not
responsible for these adaptations.

- [Origin](#origin)
- [Imported files](#imported-files)
- [Changes made for Remora](#changes-made-for-remora)
- [KRDC bugs fixed in Remora](#krdc-bugs-fixed-in-remora)
- [Moving to a newer KRDC](#moving-to-a-newer-krdc)
- [Licenses](#licenses)
- [KRDC authors](#krdc-authors)


## Origin

| Item            | Value                                 |
|-----------------|---------------------------------------|
| Repository      | <https://invent.kde.org/network/krdc> |
| Branch          | `master`, future version 27.04        |
| Version         | 27.03.70                              |
| Imported commit | `ea98845e`                            |

The first import came from commit `19d4a73e`, of 22 December 2026. The Git branch
`krdc-upstream` has KRDC's code without any change, one commit for each import.


## Imported files

| Folder           | Contents                                            |
|------------------|-----------------------------------------------------|
| `core/`          | Shared library, complete                            |
| `rdp/`           | RDP plugin, complete                                 |
| `vnc/`           | VNC plugin, complete                                 |
| `autotests/`     | Tests, except those of SPICE and KRDC's own windows |
| `cmake/modules/` | `FindLibSSH.cmake`                                  |

`git ls-files thirdparty/krdc` gives the full list.

KRDC's user interface and its SPICE plugin are not imported.


## Changes made for Remora

Files missing from this list are identical to KRDC's.


### `CMakeLists.txt`

This file replaces KRDC's top-level one, from which it is adapted. It only builds the
engine and its tests. All dependencies are required.

The build stops if a test is missing. KRDC skips it silently when a dependency is absent.


### `autotests/CMakeLists.txt`

- The tests of KRDC's user interface are removed.
- The clipboard test also works with Debian's `xvfb-run`. The help of that tool does not
  mention the option KRDC looks for.


### Installing next to KRDC

Remora and KRDC can be installed together, so they share no file, setting or marker.
Names used only in the source code are unchanged, to bring over KRDC fixes easily.

| Item             | KRDC                             | Remora                             |
|------------------|----------------------------------|------------------------------------|
| Shared library   | `libkrdccore`                    | `libremora_krdccore`, private      |
| Plugins          | `krdc/krdc_*plugin`              | `remora/remora_*plugin`            |
| Settings file    | `krdcrc`                         | `remorarc`                         |
| Translations     | `krdc`                           | `remora`                           |
| Clipboard marker | `application/x-krdc-source-view` | `application/x-remora-source-view` |

- Files changed: the `CMakeLists.txt` of `core/`, `rdp/` and `vnc/`, `core/krdc.kcfg` and
  `core/remoteconnection.cpp`.
- KRDC's headers, settings description and settings modules are not installed.
- Messages shown to the user name Remora instead of KRDC. This changes `rdp/rdperror.cpp`,
  `rdp/rdpview.cpp`, `rdp/rdppreferences.ui`, `vnc/vncconnection.cpp` and
  `vnc/vncpreferences.ui`.


### Passwords

- Passwords are saved in the keychain under `Remora` instead of `KRDC`. The two
  applications never read or replace each other's passwords. This changes
  `core/remoteconnection.cpp`.
- KRDC can save the RDP gateway and proxy passwords in its settings file, in plain text.
  These two settings are removed, with their form fields.
- The gateway password is asked for when connecting. It can then be saved in the keychain,
  as KRDC already does.
- The password of an RDP proxy is asked for before connecting, and can be saved in the
  keychain. FreeRDP reports a refused password as any network error: Remora reads the
  answer of the proxy itself, stops at the first refusal, and asks again. This adds
  `rdp/rdpproxy`.
- With a gateway and a proxy, FreeRDP connects to the gateway directly and sends it the
  login of the proxy. Remora connects to the proxy. Behind a gateway that uses RPC, the
  answer of the proxy cannot be read.
- The tests of the proxy are Remora's own, in `autotests/`: `savedpasswordtest.cpp`, with
  `fakeproxy`.
- Remora keeps the list of its keychain entries in its settings, without the passwords, so
  it can delete them, all at once or one by one. This adds `core/savedpasswords`, called
  from `core/remoteconnection.cpp`.
- The box that saves a password is not checked, unless a saved password was refused.
  KRDC remembers the last choice for each host, in the setting `walletSupport`, which is
  removed. This changes `core/hostsettings`, `core/remoteconnection`,
  `rdp/rdpconnection.cpp` and `vnc/vncconnection`.
- After a refused password, the error is shown at the size of normal text, not as a title.
  This changes `core/remoteview.cpp`.
- A password that the user typed without saving it can stay in memory, for the next
  sessions of the same window. `setKeptPasswords()` of `core/remoteconnection` shares it
  between them. The password of the RDP gateway is not kept. This also changes
  `rdp/rdpconnection` and `vnc/vncconnection.cpp`. In `autotests/`:
  `rdpconnectiontest.cpp` and `sshtunneltest.cpp`.
- Files changed: `core/krdc.kcfg`, and in `rdp/`: `rdphostsettings`,
  `rdphostsettingsdialog.cpp`, `rdppreferences.ui`, `rdpsession.cpp`, `rdpsettingsform.h`,
  `rdpconnection.cpp` and `rdpviewfactory.cpp`.


### RDP encryption and certificates

- Encryption with TLS is required by default. RDP's own security is only offered to the
  server when this is turned off for a host.
- Each host has its own way of checking the server certificate. An unknown certificate is
  either refused, or accepted if the user agrees, as in KRDC. A host can also accept only
  the certificates of a chosen authority.
- The check against a chosen authority is Remora's own. This adds `rdp/rdpcertificate` and
  `autotests/rdpcertificatetest.cpp`.
- Accepted certificates are kept in Remora's data folder. KRDC uses FreeRDP's folder,
  shared with other applications.
- The question about the certificate always comes before the one about the password. In
  KRDC, the password comes first with the servers that do not use NLA, such as xrdp.
- Files changed: the top-level `CMakeLists.txt`, those of `rdp/` and `autotests/`, and in
  `rdp/`: `rdphostsettings`, `rdpsession`, `rdpconnection` and `rdperror.cpp`. In
  `autotests/`: `fakerdpserver` and `rdpconnectiontest.cpp`.


### RDP gateway or proxy without an address

- Remora refuses to connect when a gateway or a proxy is turned on but has no address.
  KRDC then connects directly, which the user did not ask for.
- KRDC's conversion of older settings can turn off a proxy that has an empty address.
  Remora keeps the option when it is already set.
- Files changed: `rdp/rdphostsettings`. In `autotests/`: `rdphostsettingstest.cpp`,
  where the test of KRDC's choice is removed, and `rdpconnectiontest.cpp`.


### VNC encryption and certificates

- KRDC refuses the VNC servers that show a certificate. Remora checks it against the
  authorities of the system, or against a chosen one. An unknown certificate is either
  refused, or accepted if the user agrees, as for RDP.
- libvncclient cannot ask about a certificate. Remora takes it from the GnuTLS session
  when libvncclient refuses it. If the user accepts, Remora connects again and trusts
  only this certificate. This adds `vnc/vncservercertificate`, and a direct dependency
  on GnuTLS, which libvncclient must use.
- Accepted certificates are kept in Remora's data folder, in `vnc/server`.
- A host can require encryption with a certificate. Remora then refuses the other types
  of security before it sends a password or shows the desktop.
- A client certificate can be set for the servers that ask for one. This adds
  `vnc/vncclientcertificate`.
- The key of this certificate can be protected by a passphrase, which Remora asks for and
  can save in the keychain. libvncclient only reads a key without a passphrase, from a
  file: Remora gives it one that only exists in memory, until the connection is made.
- Without encryption, Remora asks before it sends a user name and a password that others
  on the network could read.
- The session also handles the data that GnuTLS has already read, before it waits for the
  server.
- Files changed: the top-level `CMakeLists.txt`, those of `vnc/` and `autotests/`, and in
  `vnc/`: `vncclientthread`, `vncconnection`, `vnchostsettings` and `vncview`.
- The tests are Remora's own: `vncencryptiontest.cpp`, `fakevencryptserver` and
  `testcertificates`, in `autotests/`. `savedpasswordtest.cpp` also uses them.


### Encryption state

- The engine tells the application how well a session is protected. Remora can then warn
  the user. This adds `encryption()` to `core/remoteconnection`.
- Files changed: in `rdp/`: `rdpsession` and `rdpconnection`. In `vnc/`: `vncclientthread`
  and `vncconnection`. In `autotests/`: `rdpconnectiontest.cpp`.


### SSH tunnel

- The windows that ask for a password say whether it is for the SSH server or for the VNC
  server.
- An SSH tunnel protects the connection. Remora then does not warn that a VNC session or
  password is readable on the network. This adds `usesSshTunnel()` to
  `core/remoteconnection`.
- KRDC checks the certificate of the server for `127.0.0.1`, the local end of the
  tunnel. Remora checks it for the address of the server. A certificate that the user
  accepted stays accepted, although the port of the tunnel changes each time.
- With a tunnel, RDP connects to nothing else: a proxy set in the environment is ignored.
- Files changed: the top-level `CMakeLists.txt`, `core/remoteconnection`,
  `rdp/rdpsession`, `rdp/rdpconnection.cpp`, `vnc/vncclientthread` and
  `vnc/vncconnection.cpp`. In `autotests/`: `CMakeLists.txt`, `sshtunneltest.cpp` and
  `vnctest.cpp`.
- `autotests/tunnelcertificatetest.cpp` is Remora's own.


### Network cuts

- A connection is lost when the server has not answered for 30 seconds. KRDC gives up
  after about 4 seconds with VNC, and FreeRDP after about 10. This adds
  `core/lostconnection`.
- KRDC does not notice that the connection of an SSH tunnel is cut. Remora does, and
  tells it as the loss of the session.
- Closing a session does not wait for the SSH server any more, as this froze the
  application. This adds `stopInBackground()` to `core/sshtunnelthread`.
- An attempt to connect to a VNC server lasts at most 20 seconds, instead of 60.
- Files changed: `core/CMakeLists.txt`, `core/remoteconnection.cpp`,
  `core/sshtunnelthread`, `rdp/rdpsession.cpp` and `vnc/vncclientthread`. In `autotests/`:
  `fakevncserver.cpp` and `sshtunneltest.cpp`.


### Microphone and copied passwords

- The microphone has its own setting for RDP, off by default. KRDC shares it whenever the
  sound is played on this computer.
- RDP can also keep the passwords that a password manager marks, as VNC does in KRDC.
- Files changed: in `rdp/`: `rdphostsettings`, `rdpsession.cpp` and `rdpconnection.cpp`.
  In `autotests/`: `rdpclipboardtest.cpp`.


### Messages from an RDP gateway

- The window that asks to accept the message of a gateway has a clearer text. When Remora
  reconnects without the user, it does not ask again about a message already accepted.
- The other messages of the gateway go to the application, which shows them in the
  window of the session. KRDC shows a notification of the desktop. This adds the signal
  `gatewayMessage()` to `core/remoteconnection.h`.
- Files changed: `core/remoteconnection.h`, and in `rdp/`: `rdpsession.cpp`,
  `rdpconnection` and `rdpview`. In `autotests/`: `CMakeLists.txt` and
  `rdpconnectiontest.cpp`.


### Changed certificates

- The application knows when a server or a gateway shows another certificate than the one
  accepted for good, and whether the new one is accepted. Remora writes it in the history
  of the connections. This adds the signal `certificateChanged()` to
  `core/remoteconnection.h`.
- Files changed: `core/remoteconnection`, in `rdp/`: `rdpsession` and `rdpconnection`, and
  in `vnc/`: `vncclientthread`, `vncconnection` and `vncservercertificate`. In
  `autotests/`: `CMakeLists.txt`, `rdpconnectiontest.cpp`, `vncencryptiontest.cpp` and
  `testcertificates`.


### VNC mouse on a slow connection

- The mouse moves that wait to be sent are replaced by the last one. Clicks are always
  sent, where they were made.
- Files changed: `vnc/vncclientthread`. In `autotests/`: `vnctest.cpp`.


### Refreshing the image

- The application can ask a VNC server for the whole image again, when a part of it is
  wrong: the KRDC bug 124307. This adds `supportsRefresh()` and `refresh()` to
  `core/remoteconnection`.
- Files changed: `core/remoteconnection`, and in `vnc/`: `vncclientthread` and
  `vncconnection`. In `autotests/`: `fakevncserver` and `vnctest.cpp`.


### VNC desktops with an unusual width

- A test checks that the image of a desktop is not slanted when its width is not a
  multiple of 4 pixels, as in the KRDC bug 264806. The code of KRDC is right.
- Files changed: only in `autotests/`: `fakevncserver` and `vnctest.cpp`.


### Resolution and screenshots

- A screenshot of a VNC session has the resolution of the remote desktop, as with RDP.
  KRDC gives the image as the window shows it.
- When the remote desktop follows the size of the window, Remora never asks a VNC server
  for less than 200 pixels or more than 8192, the limits of RDP. It rounds the size
  down, so that no scroll bar appears.
- Files changed: `vnc/vncview`. In `autotests/`: `fakevncserver` and `vnctest.cpp`.


### Zoom

- The engine tells the application the size of the remote desktop without zoom. Remora can
  then fit its width or its height to the window. This adds `actualSize()` to
  `core/remoteview`.
- Scaling an RDP desktop during a session no longer changes the settings of the host. The
  VNC view already did so.
- Files changed: `core/remoteview` and `rdp/rdpview`. In `autotests/`: `vnctest.cpp`.


### Shortcut of the full screen

- One action of the application can keep its shortcuts while the keyboard is captured.
  Remora uses it to enter and leave the full screen. This adds `setLocalAction()` to
  `core/remoteview`.


### Shared folder during an RDP session

- The user can choose, change or stop the shared folder while connected. KRDC only reads
  it from the settings when connecting. This adds `supportsFolderSharing()`,
  `sharedFolder()` and `setSharedFolder()` to `core/remoteconnection`.
- `rdp/rdpremovabledrives` shares any folder, and not only the removable drives. FreeRDP's
  channel for drives is therefore always open, even when nothing is shared.
- `rdp/sharedfolderfield.cpp` does not wait for the window that chooses another folder, as
  the session can end while it is open.
- Files changed: `core/remoteconnection`, and in `rdp/`: `rdpremovabledrives`,
  `rdpsession`, `rdpconnection` and `sharedfolderfield.cpp`. In `autotests/`:
  `CMakeLists.txt` and `fakerdpserver`.
- `autotests/rdpsharedfoldertest.cpp` is Remora's own.


### Selected text

- An option of the server also shares the text that is only selected, which the middle
  button pastes. KRDC only shares the clipboard.
- Files changed: `core/hostsettings` and `core/remoteconnection`. In `autotests/`:
  `clipboardtest.cpp`.


### Failure messages

- Remora only shows one short sentence when a connection fails. The messages that needed
  their title to be understood are now complete sentences.
- Files changed: `core/connectionerror.cpp`, `rdp/rdpconnection.cpp`, `rdp/rdperror.cpp`
  and `vnc/vncconnection.cpp`.


## KRDC bugs fixed in Remora


### VNC desktop too large

A VNC server chooses the size of its desktop. KRDC accepts up to 2 GB, and all the
sessions end if this memory is not available. Remora refuses more than 512 MB, and ends
only this session. This changes `vnc/vncclientthread.cpp`. No test checks it.


### Copied text in the VNC log

With the debug messages on, KRDC writes each text copied on the server to its log. This
message is removed from `vnc/vncclientthread.cpp`.


### Pointer when only viewing

When an RDP session is view only, KRDC shows the normal pointer, but the server then
replaces or hides it. The normal pointer now stays, as KRDC does with VNC. The server
may still draw the pointer of the remote desktop in the image.

This changes `core/remoteview.cpp` and `rdp/rdpview.cpp`. In `autotests/`,
`rdpinputtest.cpp` checks it, with an addition to `fakerdpserver`.


### RDP crash when the size changes

When the size of an RDP session changes, FreeRDP gets a new image to draw in. If FreeRDP
fails to change the size, KRDC deletes this image, although FreeRDP can still use it.
Remora keeps it.

This changes `rdp/rdpsession.cpp`. No test checks it, as FreeRDP does not fail on demand.


## Moving to a newer KRDC

KRDC 27.04 is not released yet: its code still changes. All its changes come to Remora the
same way, even a single fix. A fix applied directly to `main` could conflict with the next
import.

In a new clone, first create the local branch `krdc-upstream`:

```sh
git branch krdc-upstream origin/krdc-upstream
```

`scripts/krdc-update.sh` needs Git and a network access, but not Docker:

| Command           | Effect                                                         |
|-------------------|----------------------------------------------------------------|
| `check`           | Lists what is new in the imported folders, and changes nothing |
| `import`          | Copies KRDC's code to `krdc-upstream`, in one commit           |
| `import <commit>` | The same, up to this commit of KRDC                            |
| `diff`            | Writes Remora's changes as patches in `build/krdc-changes/`    |


### When to check

- Once a month, until KRDC creates its branch `release/27.04`.
- When this branch appears, then at the release of 27.04 and of its bug fix versions.
- At once, for a security fix.

The script follows `release/27.04` as soon as it exists, and `master` before that. From then
on, `master` prepares the next version of KRDC. Moving to that one is a separate decision:
change `KRDC_RELEASE` in the script.


### Steps

1. Run `scripts/krdc-update.sh check`, and read the new commits. If a new test is about SPICE
   or KRDC's own windows, add it to `LEFT_OUT` in the script.
2. Run `scripts/krdc-update.sh import`. `main` and the current files do not change.
3. Merge in a separate branch, so that `main` stays usable:

   ```sh
   git switch --create krdc-update main
   git merge --no-ff --no-commit krdc-upstream
   ```

4. Solve the conflicts. When KRDC now has a feature or a fix that Remora had added, keep only
   one version, KRDC's if possible.
5. Update this file: [Origin](#origin), and the changes that KRDC made useless.
6. If texts changed, run `scripts/translations.sh`, then translate them.
7. Run `scripts/full-check.sh`, then try the application on a real desktop: RDP, VNC and SSH
   tunnels.
8. Commit the merge, then the translations, and bring the branch to `main`:

   ```sh
   git switch main
   git merge --ff-only krdc-update
   ```


## Licenses

| Files                                             | License                  |
|---------------------------------------------------|--------------------------|
| All, except the following                         | GPL-2.0-or-later         |
| `core/shortcutinhibition_p.h`                     | LGPL, with a choice      |
| `core/waylandinhibition.cpp`                      | LGPL, with a choice      |
| `core/waylandinhibition_p.h`                      | LGPL, with a choice      |
| `core/keyboard-shortcuts-inhibit-unstable-v1.xml` | MIT, text in the file    |
| `cmake/modules/FindLibSSH.cmake`                  | BSD-3-Clause             |
| `autotests/privatebus.conf`                       | CC0-1.0                  |

The LGPL files offer a choice between `LGPL-2.1-only`, `LGPL-3.0-only` and
`LicenseRef-KDE-Accepted-LGPL`.

A few KRDC files have no header: `CMakeLists.txt`, `.ui`, `.kcfg`, `.kcfgc`, `.json` and
`README.md`. They follow KRDC's general license, GPL-2.0-or-later.

The texts are in `LICENSES/`. Every file keeps its original header. `REUSE.toml` gives the
license of the files without one, for the automatic check.


## KRDC authors

The roles and copyrights below are the ones KRDC shows in its About dialog.

| Person                                 | Role in KRDC                     |
|----------------------------------------|----------------------------------|
| Urs Wolfer                             | Developer, maintainer            |
| Tony Murray                            | Developer                        |
| Tim Jansen                             | Former developer                 |
| Arend van Beelen jr.                   | Initial RDP backend              |
| Brad Hards                             | KRDC project mentor, GSoC 2007   |
| LibVNCServer / LibVNCClient developers | VNC client library               |

- © 2007-2016 Urs Wolfer
- © 2001-2003 Tim Jansen
- © 2002-2003 Arend van Beelen jr.
- © 2000-2002 Const Kaplinsky
- © 2000 Tridia Corporation
- © 1999 AT&T Laboratories Boston
- © 1999-2003 Matthew Chapman
- © 2009 Collabora Ltd

The imported files also carry the copyrights of Fabio Bas, Tony Murray, Arjen Hiemstra,
AceLan Kao, Rafał Lalik, David Redondo, Ilya Pominov, Andreas Schneider, Klarälvdalens
Datakonsult AB (KDAB), Red Hat Inc. and "KRDC Contributors".


### People named in commit messages

These people provided a patch or an idea without being the author of the commit:
akallabeth, Eduard Valiauka, Corentin Chary, Wouter Van Meir, deadeyes, Søren Holm,
Artem S. Tashkinov, Robin Pedersen, Flavio Stanchina, Sergei Reznikov.


### All contributors

This list comes from KRDC's full Git history, up to the original commit. It is sorted by
number of commits. Translation bots are left out.

Urs Wolfer, Tony Murray, Tim Jansen, Fabio Bas, Laurent Montel, Albert Astals Cid,
Heiko Becker, Friedrich W. H. Kossebau, Brad Hards, Christoph Feck, Nicolas Fella,
Abner Silva, Arend van Beelen jr., Dirk Mueller, Stephan Binner, Arjen Hiemstra, AceLan
Kao, Shaheed Haque, Burkhard Lück, Guillaume Pothier, Malcolm Hunter, David Faure,
Stephan Kulow, Alexander Neundorf, Andreas Kling, Jeremy Whiting, Pino Toscano,
Alexander Lohnau, David Gross, George Kiagiadakis, Justin Zobel, Nicolas Höft,
Scarlett Moore, Aleix Pol, Jakub Stachowski, Paul Brown, Jaison Lee, Nick Haghiri,
Waldo Bastian, Yuri Chornoivan, Arno Möller, Fabian Lesniak, Harald Sitter, Oleg
Chernovskiy, Aaron J. Seigo, Alexander Volkov, Carlo Segato, Daniel Molkentin, Jonathan
Riddell, Luca Carlon, Luke Dashjr, Nadeem Hasan, Robert Hoffmann, Adriaan de Groot,
Andreas Sturmlechner, Andrew Coles, Caleb Tennis, Chusslove Illich, Frerich Raabe, Ilya
Pominov, Kevin Funk, Luboš Luňák, Luigi Toscano, Richard Johnson, Wolfgang Bauer,
Adrian Schroeter, Allen Winter, André Wöbbeking, Aurélien Gâteau, Benjamin Meyer,
Bram Schoenmakers, Carl Schwan, Christian Ehrlicher, Dariusz Mikulski, Dominique
Devriese, Fabio Pedretti, Frank Karlitschek, Gabriel Souza Franco, Helge Deller,
Jakob Petsovits, Johnny Jazeix, Jordan Callicoat, Luciano Montanaro, Matthias Fuchs,
Michal Belica, Peter Penz, Pradeepto Bhattacharya, Rafał Lalik, Raphael Kubo da Costa,
Raresh Rus, Thiago Macieira, Wendi Gan, Wilco Greven, Aaron Rainbolt, Adam Hill,
Ahmad Samir, Akseli Lahtinen, Andrea Scarpino, Andreas Pakulat, Andrius Štikonas,
Andy Fawcett, Andy Goossens, Antenore Gatta, Antonio Larrosa Jimenez, Balló György,
Ben Cooksley, Ben Klopfenstein, Boudhayan Bhattacharya, Branislav Klocok, Cedric
Bregardis, Chris Howells, Christopher Chan, Cornelius Schumacher, Curious J Tuber,
Daniel Teske, Dario Freddi, David Edmundson, David Redondo, Dezheng He, Dickson Wu,
Eike Hein, Enrique Melendez, Eugene Zelenko, Fingerless Gloves, Florian Reinhard,
Gustavo P. Boiko, Ivor Hewitt, James Ots, Jan Grulich, Jeff Mitchell, Jekyll Wu,
John Tapsell, Jonathan Singer, Joshua Goins, Julius Enriquez, Kai Uwe Broulik,
Kunda Ki, Kurt Pfeifle, Kyle McColgan, Lamarque V. Souza, Lauri Watts, Lukáš Tinkl,
Manolo Valdes, Marco Martin, Marius P, Matthew Dawson, Michael Drueing, Mike Gilbert,
Nate Graham, Nick Shaforostoff, Nicolas Lécureuil, Oliver Beard, Olivier Goffart,
Oswald Buddenhagen, Patrick Spendrin, Peter Eszlari, Philipp Kiemle, Rajeesh K V,
Reza Arbab, Richard Smith, Rohan McGovern, Roman Katichev, Ryan Cumming, Schrijvers
Luc, Shimotake Kasumi, Simon Hausmann, Stefan Asserhäll, Sune Vuorela, TJ Griffiths,
Tom Albers, Torsten Rahn, Victor Nova, Werner Trobin, Yichao Yu, Zifan Xue, Ömer
Fadıl Usta, 七弦 李.
