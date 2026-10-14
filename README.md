# lack-fish

Un moteur d'échecs écrit en C, parlant le protocole UCI, basé sur une représentation **mailbox 10x12**.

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
                board.c                 │  FEN, copy-make, affichage
                   │                    │
              attacks.c    zobrist.c ───┘  offsets de direction, détection d'attaque, hachage
```

Dépendances dirigées vers le bas : `attacks` ne connaît rien de `board`, qui ne
connaît rien de `search`.

## Représentation du plateau

Mailbox **10x12** : un tableau de 120 cases, soit les 64 cases réelles entourées
d'une bordure de cases `OFFBOARD`. Un déplacement qui sort du plateau atterrit
toujours sur une sentinelle, jamais de l'autre côté du plateau — le test de bord
est donc une simple lecture, identique pour toutes les pièces :

```c
if (pos->board[sq + offset] == OFFBOARD) continue;
```

`a1 = 21`, `h8 = 98`, `square_make(file, rank) = (rank + 2) * 10 + file + 1`.
Les détails et la justification sont dans [`docs/c-primer.md`](docs/c-primer.md) §5.

## Documentation

- [`TODO.md`](TODO.md) — feuille de route, répartition des tâches, workflow git
- [`docs/c-primer.md`](docs/c-primer.md) — les concepts C nécessaires au projet
- [chessprogramming.org](https://www.chessprogramming.org) — référence du domaine
