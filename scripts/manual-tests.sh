#!/bin/bash
# SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
# SPDX-License-Identifier: GPL-2.0-or-later
# Compiles, runs the tests affected by the changes, then creates the package.

./scripts/build.sh && ./scripts/test.sh --changed && ./scripts/package.sh
