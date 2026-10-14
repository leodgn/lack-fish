# lack-fish

Un moteur d'échecs écrit en C, parlant le protocole UCI, basé sur des bitboards.

## Compiler et lancer

```bash
make          # build/lack-fish        (optimisé, -Werror)
make debug    # build/lack-fish-debug  (ASan + UBSan, remplace valgrind)
make test     # suite de tests rapide (celle de la CI)
make perft    # test de correction de la génération de coups
              #   make perft ARGS=--heavy  -> profondeurs lourdes
make run      # moteur en interactif
make fmt      # clang-format sur tout le code
make help     # liste les cibles
```

Essai rapide :

```console
$ ./build/lack-fish
uci
id name lack-fish
id author equipe lack-fish
uciok
isready
readyok
d          # commande de debug : affiche le plateau
quit
```

## Arborescence

```
include/        headers publics, un par module ; types.h contient les conventions gelées
src/            implémentations
tests/          mini framework sans dépendance + suite perft de référence
docs/           c-primer.md : le C pour qui vient de Java/Python/Rust
Makefile        build, tests, sanitizers, formatage
compile_flags.txt   fait marcher clangd (complétion, diagnostics) dans nvim/VS Code
```

## Architecture

```
                   uci.c  ──────────────┐  dialogue avec l'interface graphique
                     │                  │
                   search.c             │  alpha-beta, iterative deepening
                   │     │              │
              eval.c    tt.c            │  évaluation statique / transpositions
                   │                    │
               movegen.c ─── perft.c ───┤  génération de coups + son test de correction
                   │                    │
                board.c                 │  FEN, copy-make, détection d'échec
                   │                    │
              bitboard.c   zobrist.c ───┘  primitives 64 bits, tables d'attaque, hachage
```

Dépendances dirigées vers le bas : `bitboard` ne connaît rien de `board`, qui ne
connaît rien de `search`.

## Documentation

- [`TODO.md`](TODO.md) — feuille de route, répartition des tâches, workflow git
- [`docs/c-primer.md`](docs/c-primer.md) — les concepts C nécessaires au projet
- [chessprogramming.org](https://www.chessprogramming.org) — référence du domaine
