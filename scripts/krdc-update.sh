#!/bin/bash
# SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
# SPDX-License-Identifier: GPL-2.0-or-later
# Follows the changes of KRDC, whose code is on the branch krdc-upstream. See UPSTREAM.md.
#   check            lists what is new in KRDC, and changes nothing
#   import [commit]  copies KRDC's code to krdc-upstream, in one commit. Merging it is up to you.
#   diff             writes Remora's changes to KRDC's code in build/krdc-changes/, one patch per file
source "$(dirname "$0")/common.sh"

# The version of KRDC that Remora follows: its branch if it exists, else master
KRDC_RELEASE=${KRDC_RELEASE:-27.04}
KRDC_URL=${KRDC_URL:-https://invent.kde.org/network/krdc.git}
UPSTREAM_BRANCH=krdc-upstream
CLONE=$ROOT/.cache/krdc.git
ENGINE=thirdparty/krdc
IMPORTED=(core rdp vnc autotests cmake/modules/FindLibSSH.cmake)
# The tests of SPICE and of KRDC's own windows
LEFT_OUT=(
    autotests/bookmarkstoretest.cpp
    autotests/connectionopenertest.cpp
    autotests/connectionstatuswidgettest.cpp
    autotests/connectiontabtest.cpp
    autotests/fakespiceserver.cpp
    autotests/fakespiceserver.h
    autotests/hostsettingseditortest.cpp
    autotests/newconnectionpagetest.cpp
    autotests/remotedesktopsmodeltest.cpp
    autotests/sessionactionstest.cpp
    autotests/spiceconnectiontest.cpp
    autotests/spicefiletest.cpp
)

cd "$ROOT"

fail() {
    echo "FAILED: $1" >&2
    exit 1
}

krdc() {
    git --git-dir="$CLONE" "$@"
}

# version_of COMMIT: the version of KRDC at this commit, such as 27.03.70
version_of() {
    krdc show "$1:CMakeLists.txt" | awk -F'"' '
        /set *\(RELEASE_SERVICE_VERSION_MAJOR/ { major = $2 }
        /set *\(RELEASE_SERVICE_VERSION_MINOR/ { minor = $2 }
        /set *\(RELEASE_SERVICE_VERSION_MICRO/ { micro = $2 }
        END { print major "." minor "." micro }'
}

# Sets old, the commit imported last, and new, the last one of the KRDC branch to follow
fetch_krdc() {
    git rev-parse --quiet --verify "refs/heads/$UPSTREAM_BRANCH" >/dev/null || fail "there is no branch $UPSTREAM_BRANCH"
    old=$(git log -1 --format=%B "$UPSTREAM_BRANCH" -- "$ENGINE" | sed -n 's/^Commit: //p')
    [ -n "$old" ] || fail "the last commit of $UPSTREAM_BRANCH does not name a commit of KRDC"

    if [ ! -d "$CLONE" ]; then
        mkdir -p "$ROOT/.cache"
        git init --quiet --bare "$CLONE"
    fi
    echo "Reading $KRDC_URL..."
    krdc fetch --quiet --prune --no-tags "$KRDC_URL" \
        '+refs/heads/master:refs/heads/master' '+refs/heads/release/*:refs/heads/release/*'
    krdc rev-parse --quiet --verify "$old^{commit}" >/dev/null || fail "KRDC has no commit $old"

    branch=master
    if krdc rev-parse --quiet --verify "refs/heads/release/$KRDC_RELEASE" >/dev/null; then
        branch=release/$KRDC_RELEASE
    fi
    new=$(krdc rev-parse "refs/heads/$branch")
}

# Adds the files left out to the paths given to git, as exceptions
paths() {
    printf '%s\n' "${IMPORTED[@]}" "${LEFT_OUT[@]/#/:(exclude)}"
}

show_news() {
    local paths
    mapfile -t paths < <(paths)
    printf 'Imported: %s, version %s\n' "$(krdc rev-parse --short "$old")" "$(version_of "$old")"
    printf 'KRDC now: %s, version %s, branch %s\n\n' "$(krdc rev-parse --short "$new")" "$(version_of "$new")" "$branch"
    if krdc diff --quiet "$old" "$new" -- "${paths[@]}"; then
        echo "Nothing new in the code that Remora uses."
        return 1
    fi
    echo "New commits:"
    # A release branch has copies of fixes made on master: those already imported are not listed
    krdc --no-pager log --no-merges --cherry-pick --right-only --date=short --format='  %h %ad %s' \
        "$old...$new" -- "${paths[@]}"
    printf '\nFiles added (A), deleted (D) or renamed (R):\n'
    krdc --no-pager diff --name-status --diff-filter=ADR "$old" "$new" -- "${paths[@]}" | sed 's/^/  /'
    echo
    krdc --no-pager diff --shortstat "$old" "$new" -- "${paths[@]}"
}

import_krdc() {
    if [ -n "${1:-}" ]; then
        new=$(krdc rev-parse --quiet --verify "$1^{commit}") || fail "KRDC has no commit $1"
        krdc merge-base --is-ancestor "$new" "refs/heads/$branch" || fail "the commit $1 is not on the branch $branch"
    fi
    show_news || return 0

    local work paths version
    mapfile -t paths < <(paths)
    version=$(version_of "$new")
    # A separate folder: the current branch and its files do not change
    work=$(mktemp -d)
    trap 'git worktree remove --force "'"$work"'/tree" 2>/dev/null || true; rm -rf -- "'"$work"'"' EXIT
    git worktree add --quiet "$work/tree" "$UPSTREAM_BRANCH"
    rm -rf -- "${work:?}/tree/$ENGINE"
    mkdir -p "$work/tree/$ENGINE"
    krdc archive "$new" -- "${paths[@]}" | tar -x -C "$work/tree/$ENGINE"
    cat >"$work/message" <<EOF
Update the KRDC engine to version $version

Unmodified copy of the same folders, from KRDC's branch $branch. All credit for
this code goes to the KRDC authors.

The tests of SPICE and of KRDC's own user interface are left out.

Source: https://invent.kde.org/network/krdc
Commit: $new
EOF
    git -C "$work/tree" add --all --force -- "$ENGINE"
    git -C "$work/tree" commit --quiet \
        --author="KRDC authors <https://invent.kde.org/network/krdc>" --file="$work/message"
    printf '\nImported in the branch %s. Next: see "Moving to a newer KRDC" in UPSTREAM.md.\n' "$UPSTREAM_BRANCH"
}

write_changes() {
    local folder=$ROOT/build/krdc-changes base file count=0
    # An import that is not merged yet is not a change made by Remora
    base=$(git merge-base HEAD "$UPSTREAM_BRANCH")
    rm -rf -- "$folder"
    while IFS= read -r -d '' file; do
        mkdir -p "$folder/$(dirname "${file#"$ENGINE"/}")"
        git diff --no-renames "$base" HEAD -- "$file" >"$folder/${file#"$ENGINE"/}.patch"
        count=$((count + 1))
    done < <(git diff --no-renames --name-only -z "$base" HEAD -- "$ENGINE")
    echo "$count patches written in $folder"
}

case "${1:-}" in
check)
    fetch_krdc
    show_news || true
    ;;
import)
    fetch_krdc
    import_krdc "${2:-}"
    ;;
diff)
    write_changes
    ;;
*)
    echo "Usage: $0 check | import [commit] | diff" >&2
    exit 1
    ;;
esac
