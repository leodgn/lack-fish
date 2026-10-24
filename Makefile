# Makefile de lack-fish.
#
#   make           -> build/lack-fish (optimise, warnings = erreurs)
#   make debug     -> build/lack-fish-debug, avec ASan + UBSan (remplace valgrind)
#   make test      -> compile et lance la suite de tests (en mode debug)
#   make perft     -> suite perft (test de correction de movegen, lancee en CI)
#                     make perft ARGS=--heavy  pour les profondeurs lourdes
#   make run       -> lance le moteur en interactif
#   make fmt       -> clang-format sur tout le code
#   make release   -> archive le binaire sous releases/lack-fish-<version>
#   make clean     -> supprime build/

CC      := gcc
CSTD    := -std=c17 -D_POSIX_C_SOURCE=200809L
WARN    := -Wall -Wextra -Werror -Wshadow -Wstrict-prototypes
# -Wconversion est instructif mais bruyant (`Square to = from + 8;` le declenche).
# A activer si l'equipe le decide : make WARN="$(WARN) -Wconversion"

INC     := -Iinclude
# -MMD -MP : genere les .d pour que make recompile quand un .h change.
DEPFLAGS := -MMD -MP

RELEASE_FLAGS := -O3 -DNDEBUG
DEBUG_FLAGS   := -O0 -g3 -fsanitize=address,undefined -fno-omit-frame-pointer

# Version lue dans git et compilee dans le binaire, pour que chaque binaire
# sache se nommer : sans ca, deux versions annoncent le meme `id name` et un
# PGN d'il y a trois semaines devient inexploitable.
#
# --dirty est le garde-fou qui compte. Un binaire compile avec des modifs non
# committees s'annonce "v0.1-3-gabc1234-dirty" : impossible de prendre une
# mesure de force pour un resultat reproductible. (--dirty ne voit que les
# fichiers SUIVIS.)
# --always evite une chaine vide tant qu'aucun tag n'existe, et le repli
# `unknown` couvre la compilation hors d'un depot git (archive, tarball).
VERSION  := $(shell git describe --tags --always --dirty 2>/dev/null || echo unknown)
VERFLAGS := -DLF_VERSION='"$(VERSION)"'

BUILD   := build
# Binaires archives : hors de build/, qui est efface par make clean. Une
# version archivee ne sert qu'a etre rejouee dans cutechess des semaines plus
# tard, donc elle doit survivre a un make clean. Ignore par git : un binaire se
# reconstruit depuis son tag, et sa diffusion passe par les releases GitHub.
RELEASES := releases
BIN     := $(BUILD)/lack-fish
BIN_DBG := $(BUILD)/lack-fish-debug
BIN_TEST:= $(BUILD)/run-tests
BIN_PERFT:= $(BUILD)/run-perft
ARGS    :=

# VERSION ne vient d'aucun fichier : poser un tag ou salir l'arbre ne modifie
# la date d'aucune source, donc make ne recompile rien et le binaire garde la
# chaine de la compilation precedente. C'est le garde-fou --dirty qui tombe
# exactement dans le cas ou il sert.
#
# Ce temoin materialise VERSION dans un fichier dont la date ne bouge QUE
# quand la chaine change, et dont uci.o (seul utilisateur de LF_VERSION)
# depend. Pas de .PHONY ici : un prerequis phony forcerait la recompilation a
# chaque make.
VERSION_STAMP := $(BUILD)/version.stamp

$(VERSION_STAMP): FORCE
	@mkdir -p $(dir $@)
	@[ "$$(cat $@ 2>/dev/null)" = '$(VERSION)' ] || echo '$(VERSION)' > $@

# main.c est isole : les tests ont leur propre main et relient le reste.
SRC       := $(filter-out src/main.c,$(wildcard src/*.c))
# perft_suite.c a son propre main -> binaire separe, pas dans run-tests.
TEST_SRC  := $(filter-out tests/perft_suite.c,$(wildcard tests/*.c))
PERFT_SRC := tests/perft_suite.c

OBJ_REL  := $(patsubst %.c,$(BUILD)/release/%.o,$(SRC) src/main.c)
OBJ_DBG  := $(patsubst %.c,$(BUILD)/debug/%.o,$(SRC) src/main.c)
OBJ_TEST := $(patsubst %.c,$(BUILD)/debug/%.o,$(SRC)) \
            $(patsubst %.c,$(BUILD)/debug/%.o,$(TEST_SRC))
# perft tourne en release : en -O0 sous ASan c'est ~50x plus lent.
OBJ_PERFT := $(patsubst %.c,$(BUILD)/release/%.o,$(SRC)) \
             $(patsubst %.c,$(BUILD)/release/%.o,$(PERFT_SRC))

.PHONY: all debug test perft run release fmt fmt-check clean help gui FORCE
FORCE:
.DEFAULT_GOAL := all

all: $(BIN)
debug: $(BIN_DBG)

$(BIN): $(OBJ_REL)
	@mkdir -p $(dir $@)
	$(CC) $(RELEASE_FLAGS) $^ -o $@

$(BIN_DBG): $(OBJ_DBG)
	@mkdir -p $(dir $@)
	$(CC) $(DEBUG_FLAGS) $^ -o $@

$(BIN_TEST): $(OBJ_TEST)
	@mkdir -p $(dir $@)
	$(CC) $(DEBUG_FLAGS) $^ -o $@

$(BIN_PERFT): $(OBJ_PERFT)
	@mkdir -p $(dir $@)
	$(CC) $(RELEASE_FLAGS) $^ -o $@

$(BUILD)/release/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CSTD) $(WARN) $(INC) -Itests $(DEPFLAGS) $(VERFLAGS) $(RELEASE_FLAGS) -c $< -o $@

$(BUILD)/debug/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CSTD) $(WARN) $(INC) -Itests $(DEPFLAGS) $(VERFLAGS) $(DEBUG_FLAGS) -c $< -o $@

# Seul uci.c lit LF_VERSION : inutile de recompiler tout le moteur quand la
# version change.
$(BUILD)/release/src/uci.o $(BUILD)/debug/src/uci.o: $(VERSION_STAMP)

test: $(BIN_TEST)
	./$(BIN_TEST)

perft: $(BIN_PERFT)
	./$(BIN_PERFT) $(ARGS)

run: $(BIN)
	./$(BIN)

# Fige le binaire sous son nom de version, pour pouvoir opposer deux versions
# dans cutechess-cli sans recompiler a chaque fois.
#
# Ce n'est PAS la cible pour tester un candidat : le candidat, c'est
# build/lack-fish, que l'entree cutechess `lack-fish` suit a chaque make.
# `make release` ne sert qu'a figer une version publiable, d'ou le refus de
# tourner sur un arbre sale : un binaire compile avec des modifs non
# committees n'est pas reproductible, donc pas publiable. (Un arbre propre
# mais pas sur un tag passe : figer une reference en cours de route est
# legitime, et le nom le dira -- lack-fish-v0.1-3-gabc1234.)
release: $(BIN)
	@case '$(VERSION)' in *-dirty|unknown) \
	  echo "make release: version '$(VERSION)' -- arbre sale ou hors depot git."; \
	  echo "  committe ou stash avant de figer une version."; \
	  echo "  pour tester un candidat, c'est build/lack-fish qu'on utilise."; \
	  exit 1;; esac
	@mkdir -p $(RELEASES)
	cp $(BIN) $(RELEASES)/lack-fish-$(VERSION)
	@echo "-> $(RELEASES)/lack-fish-$(VERSION)"

fmt:
	clang-format -i $(wildcard src/*.c include/*.h tests/*.c tests/*.h)

fmt-check:
	clang-format --dry-run --Werror $(wildcard src/*.c include/*.h tests/*.c tests/*.h)

clean:
	rm -rf $(BUILD)

help:
	@sed -n '3,11p' Makefile

-include $(shell find $(BUILD) -name '*.d' 2>/dev/null)

BIN_GUI     := $(BUILD)/lack-fish-gui
GUI_SRC     := $(wildcard gui/*.c)
RAYLIB_CFLAGS := $(shell pkg-config --cflags raylib)
RAYLIB_LIBS   := $(shell pkg-config --libs raylib)

gui: $(BIN_GUI)

$(BIN_GUI): $(GUI_SRC) $(patsubst %.c,$(BUILD)/release/%.o,$(SRC))
	@mkdir -p $(dir $@)
	$(CC) $(CSTD) $(WARN) $(INC) $(RELEASE_FLAGS) $(RAYLIB_CFLAGS) $^ $(RAYLIB_LIBS) -o $@
