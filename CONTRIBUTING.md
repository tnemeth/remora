# Contributing to Remora

Everyone is welcome, with or without experience. You can report a bug, review a
translation, try Remora on a server we do not have, improve a text or change the code.

Read [VISION.md](VISION.md) first if you want to add a feature. The code, the discussions
and the commit messages are in English.


## Code of conduct

The project follows the [KDE Code of Conduct](https://kde.org/code-of-conduct/). To
report a problem, write to the maintainer: <tnemeth@free.fr>.


## How decisions are made

- The maintainer is Thomas Nemeth.
- Discussions are public, in the issues and the pull requests. Anyone can take part.
- We look for an agreement. Without one, the maintainer decides and explains why.
- Someone who contributes regularly can become a maintainer too.


## Ways to help

- **Report a bug:** see [Report a bug](README.md#report-a-bug).
- **Review a translation:** most languages have not been read by a native speaker. See
  [Translations](README.md#translations).
- **Try a real server:** a Windows server, an RDP gateway or a printer. These only have
  automatic tests.


## Change the code

1. For a large change, open an issue first, to agree on it.
2. Compile and test with the scripts described in
   [Build and package](README.md#build-and-package). Docker is the only tool you need.
3. Add a test when you fix a bug or add a feature.
4. Run `scripts/test.sh`, and `scripts/analyze.sh` for a new piece of code.
5. Open a pull request.

A few rules:

- One subject for each commit, with a message that says what changes for the user.
- Every new file has an SPDX header with its author and its license. For a file that
  cannot have one, use `REUSE.toml`.
- The texts shown to the user go through `i18n`, and follow the [KDE
  guidelines](https://develop.kde.org/hig/).
- Change the code of `thirdparty/krdc` only when needed, and describe the change in
  [UPSTREAM.md](UPSTREAM.md). If it also helps KRDC, propose it to KRDC.
- You answer for what you send, whatever tools you used. Do not name a tool as an
  author.


## License

You keep the copyright of your work. There is no agreement to sign. Your contribution has
the license of the files that you change, given in the [README](README.md#license).
