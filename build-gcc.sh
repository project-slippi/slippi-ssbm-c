#!/usr/bin/env bash

# errors, undefined variables, and pipe failure exit the script early
set -Eeuo pipefail

# if arguments were passed in and there weren't exactly 2, and the first
# one wasn't "--flags", then output a usage blob and then exit (errorlevel 2)
if (( $# != 0 )) && [[ $# != 2 || $1 != --flags ]]; then
    printf 'Usage: %s [--flags "GCC options"]\n' "${0##*/}" >&2
    exit 2
fi

SCRIPT_DIR=$(cd "$(dirname "${BASH_SOURCE[0]}")" &>/dev/null && pwd -P)
cd -- "$SCRIPT_DIR"

declare -A ANSI
ANSI[RESET]='\e[0m'
ANSI[BLUE]='\e[0;38;2;115;186;238m'
ANSI[CYAN]='\e[0;38;2;183;230;238m'
ANSI[ERROR]='\e[0;38;2;243;5;47m'
ANSI[GREEN]='\e[0;38;2;82;205;88m'
ANSI[PINK]='\e[0;38;2;230;162;232m'

echo # blank line

COLORIZE() {
    printf '%b' "${ANSI[$2]}$1${ANSI[RESET]}"
}

TRIM() {
    local TEXT="$*"
    TEXT="${TEXT#"${TEXT%%[![:space:]]*}"}"
    TEXT="${TEXT%"${TEXT##*[![:space:]]}"}"
    printf '%s' "$TEXT"
}

CHECK_TOOL() {
    local UPPER="${1^^}"
    local LOWER="${1,,}"
    local LABEL="$(TRIM "$PREFIX-$LOWER")"
    local COUNT=${#LABEL}
    local COLORIZED=$(COLORIZE "$LABEL" "CYAN")
    local MAX=24

    if [ $COUNT -gt $MAX ]; then
        echo "[$(COLORIZE "ERROR" "ERROR")] Tool name is greater than 18 characters!"
        exit 1
    fi

    local DIFFERENCE=$(($MAX-$COUNT))
    local PROCESSED="$COLORIZED $(printf '%*s' "$DIFFERENCE" '' | tr ' ' '.')"

    if [[ $("${COMMANDS[$UPPER]}" --version) =~ ${REGEX[$UPPER]} ]]; then
        echo " $(COLORIZE "*" "BLUE") $PROCESSED ${BASH_REMATCH[1]}"
    else
        echo "[$(COLORIZE "ERROR" "ERROR")] Could not verify ${NAMES[$UPPER]}!"
        echo "(tried to run: '${COMMANDS[$UPPER]} --version')"
        exit 1
    fi
}

# check for devkitpro
if [[ -n "${DEVKITPPC:-}" ]]; then
    if [ ! -d "$DEVKITPPC" ]; then
        echo "[$(COLORIZE "ERROR" "ERROR")] devkitPro (PPC) is configured, but tools are inaccessible!"
        echo "(are you using the devkitPro MSYS2 terminal?)"
        exit 1
    fi

    BIN="$DEVKITPPC/bin"
    PREFIX="powerpc-eabi"

    declare -A REGEX
    declare -A COMMANDS
    declare -A NAMES

    REGEX[AS]='^[[:blank:]]*([^[:cntrl:]]*[^[:space:]])'
    REGEX[GCC]='^[[:blank:]]*[^[:space:]]+[[:blank:]]+([^[:cntrl:]]*[^[:space:]])'
    REGEX[LD]='^[[:blank:]]*([^[:cntrl:]]*[^[:space:]])'

    COMMANDS[AS]="$BIN/$PREFIX-as"
    COMMANDS[GCC]="$BIN/$PREFIX-gcc"
    COMMANDS[LD]="$BIN/$PREFIX-ld"

    NAMES[AS]="assembler"
    NAMES[GCC]="compiler"
    NAMES[LD]="linker"

    echo "Checking tools..."

    CHECK_TOOL "as"
    CHECK_TOOL "gcc"
    CHECK_TOOL "ld"

    echo
    echo "[$(COLORIZE "OK" "GREEN")] devkitPro (PPC) is configured and tools are accessible!"
else
    echo "[$(COLORIZE "ERROR" "ERROR")] Please configure devkitPro for GameCube/Wii before using!"
    exit 1
fi

MEXTK_DIR=m-ex/MexTK
MEXTK=("$MEXTK_DIR/MexTK.exe")
case "$OSTYPE" in
    msys*|cygwin*) ;;
    *)
        if ! command -v mono >/dev/null; then
            echo "[$(COLORIZE "ERROR" "ERROR")] Mono is required to run MexTK.exe for DAT conversion!" >&2
            exit 1
        fi
        MEXTK=(mono "${MEXTK[@]}")
        ;;
esac

mkdir -p output
BUILD_DIR=$(mktemp -d 'output/.build-gcc.XXXXXXXX')
trap 'rm -rf -- "$BUILD_DIR"' EXIT
trap 'exit 130' INT
trap 'exit 143' TERM

EXTRA_GCC_FLAGS=()
if [[ -n ${2:-} ]]; then
    # write the flags to a response file for gcc, then
    # read that in as the extra flags for compilation
    printf '%s\n' "$2" > "$BUILD_DIR/gcc-flags.rsp"
    EXTRA_GCC_FLAGS=("@$BUILD_DIR/gcc-flags.rsp")
fi

BUILD_SCENE() {
    local SCENE=$1
    shift
    local SCENE_DIR="$BUILD_DIR/$SCENE"
    local SOURCE OBJECT ELF
    local -a OBJECTS=()

    mkdir "$SCENE_DIR"

    echo
    echo "Current directory: '$(pwd)'"
    echo
    printf 'Compiling %s...' "$SCENE"
    echo

    for SOURCE in "$@"; do
        OBJECT=${SOURCE##*/}
        OBJECT="$SCENE_DIR/${OBJECT%.c}.o"
        "${COMMANDS[GCC]}" -MMD -MP -MF "${OBJECT%.o}.d" \
            -O2 -Wall -DGEKKO -mogc -mcpu=750 -meabi -mhard-float \
            -Wno-int-conversion -Wno-switch \
            -I"$SCENE_DIR" \
            -isystem "$MEXTK_DIR" -isystem "$MEXTK_DIR/include" \
            -fpermissive "${EXTRA_GCC_FLAGS[@]}" -c "$SOURCE" -o "$OBJECT"
        OBJECTS+=("$OBJECT")
    done

    # note: mexff only does relocatable linking for scenes with multiple objects
    ELF=${OBJECTS[0]}
    if (( ${#OBJECTS[@]} > 1 )); then
        ELF="$SCENE_DIR/linked.o"
        "${COMMANDS[GCC]}" -r "${EXTRA_GCC_FLAGS[@]}" "${OBJECTS[@]}" -o "$ELF"
    fi

    # differentiate what is this script vs what is mextk
    local LABEL_MEXTK_LINES="s/^/[$(COLORIZE "MexTK" "PINK")] /"

    "${MEXTK[@]}" -ff -i "$ELF" -s mnFunction -t "$MEXTK_DIR/mnFunction.txt" \
        -l melee.link -b "$SCENE_DIR" -o "$BUILD_DIR/$SCENE.dat" -q -ow \
        2> >(sed "$LABEL_MEXTK_LINES" >&2) | sed "$LABEL_MEXTK_LINES"

    # detect mextk failure
    if [[ ! -s "$BUILD_DIR/$SCENE.dat" ]]; then
        echo "[$(COLORIZE "ERROR" "ERROR")] MexTK did not produce $SCENE.dat!" >&2
        return 1
    fi
}

BUILD_SCENE GameSetup \
    Scenes/Ranked/GameSetup.c \
    Components/CharStageBoxSelector.c \
    Components/CharStageIcon.c \
    Components/Button.c \
    Components/FlatTexture.c \
    Components/RightArrow.c \
    Components/CharPickerDialog.c \
    Components/StockIcon.c \
    Components/GameResult.c \
    Components/TurnIndicator.c \
    Game/Characters.c
BUILD_SCENE SlippiCSS Scenes/CSS/SlippiCSSSetup.c

# move artifacts into build folder
mv -f -- "$BUILD_DIR/GameSetup.dat" "$BUILD_DIR/SlippiCSS.dat" output/

echo
printf "[$(COLORIZE "OK" "GREEN")] Built 'output/GameSetup.dat' and 'output/SlippiCSS.dat'!"
echo
