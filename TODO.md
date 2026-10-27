# Feuille de route — lack-fish

Moteur d'échecs en C, protocole UCI, représentation mailbox 10x12.

> **⚠️ Ce fichier est un point chaud de conflits de merge.** Trois personnes qui
> cochent des cases dans le même fichier = conflit à chaque PR. Règles :
> - On ne coche / décoche **que les lignes de ses propres tâches**.
> - Une modif de `TODO.md` voyage dans la PR de la tâche concernée, jamais seule.
> - `git pull --rebase` avant de toucher au fichier.
> - Si ça devient pénible, on bascule le suivi vivant dans les GitHub Issues et
>   ce fichier redevient une simple roadmap figée.

## Rôles (des casquettes, pas des personnes figées)

| Tag | Qui | Domaine |
|---|---|---|
| `@dev-C1` | expérimenté en C | génération de coups, `board_do_move`, géométrie |
| `@dev-C2` | expérimenté en C | recherche, table de transposition, performance |
| `@toi` | débutant C | parsing (FEN, UCI), harnais de test, perft, outillage |
| `@echecs` | le joueur 1400 | évaluation, tables pièce-case, ouvertures, tests de parties |

`@toi` récupère volontairement les tâches **très bien spécifiées** : un parseur
FEN a une définition exacte et un test qui dit oui/non. C'est le meilleur
terrain pour apprendre le C sans se noyer dans de l'algorithmique d'échecs.

---

## Conventions gelées (ne pas changer sans accord des 3)

Ces décisions sont dans `include/types.h` et permettent de travailler en
parallèle contre des stubs :

- **Mailbox 10x12** : `board[120]`, 64 cases réelles entourées d'une bordure
  `OFFBOARD`. `a1 = 21`, `h8 = 98`, `square_make(file, rank) = (rank+2)*10 + file+1`.
  Le test de sortie du plateau est toujours `board[sq + offset] == OFFBOARD`.
- Une case contient un `Piece` qui encode pièce **et** couleur (`EMPTY`,
  `W_PAWN`…`B_KING`, `OFFBOARD`). On passe par `piece_type()` / `piece_color()`,
  jamais par des comparaisons numériques à la main.
- `Move` = `uint32_t` : bits 0‑7 départ, 8‑15 arrivée, 16‑19 flags. (En 10x12 une
  case va jusqu'à 119, donc 6 bits ne suffisent plus — c'est le seul coût visible
  de cette représentation.)
- `Position` ne contient **aucune donnée dérivée** : pas de liste de pièces, pas
  de case du roi en cache. Tout se déduit de `board[]`, donc rien ne peut se
  désynchroniser dans `board_do_move`. Les listes de pièces sont une optimisation
  de phase 4.
- Les offsets signés passent par `square_offset()` : `Square` est un `uint8_t` et
  `sq - 30` déborderait silencieusement.
- **Copy‑make** : `board_do_move(pos, m, &out)` écrit une nouvelle position et
  renvoie `false` si le coup est illégal. Pas de make/unmake pour l'instant.
- Identifiants et commentaires de code **en anglais**, docs et PR en français.
- Préfixe de module obligatoire sur toute fonction publique (`board_`,
  `attacks_`, `movegen_`, `search_`, `eval_`, `tt_`, `uci_`).

---

## Phase 0 — Socle ✅ (fait, mergé sur `main` en premier)

- [x] Arborescence `include/` `src/` `tests/` `docs/`
- [x] `types.h` : conventions gelées (mailbox 10x12, `Piece`, `Move`, `Position`)
- [x] `attacks.c` : offsets de direction + `attacks_square()` (détection d'attaque)
- [x] Tests de la représentation elle-même : géométrie du mailbox, bordure
      intacte, cavalier en h1 qui ne réapparaît pas en b3 (190 vérifications)
- [x] Headers de tous les modules, stubs qui compilent
- [x] Makefile : `all` / `debug` (ASan+UBSan) / `test` / `perft` / `run` / `fmt` / `clean`
- [x] `compile_flags.txt` pour clangd, `.clang-format`, `.gitignore`
- [x] Mini framework de test (`tests/tests.h`)
- [x] Suite perft avec les valeurs de référence, **en binaire séparé** (`make perft`)
- [x] CI GitHub Actions : `make` + `make debug` + `make test` + `make perft`
- [x] Boucle UCI minimale (`uci`, `isready`, `position`, `go`, `quit`) avec `setvbuf`
- [x] `docs/c-primer.md`

---

## Phase 1 — Plateau + génération de coups → **perft juste**

C'est **toute** la phase critique. Rien dans la recherche ou l'évaluation n'a de
valeur tant que perft ne tombe pas pile sur les nombres de référence : un moteur
qui génère un coup illégal sur 10 000 produit des parties aberrantes et des bugs
impossibles à localiser plus tard.

La géométrie du plateau est **déjà faite** (`src/attacks.c` : offsets,
`attacks_square()`, détection d'échec) et testée — c'est le bénéfice principal du
mailbox 10x12, il n'y a pas de tables d'attaque à construire. Reste :

- [x] **Parseur FEN** — `@toi` — `src/board.c` → `board_from_fen`
      6 champs : placement, trait, roques, prise en passant, demi-coups, coup.
      Doit **rejeter** une FEN invalide sans corrompre `pos`.
      Tests dans `tests/test_board.c` (déjà écrits, à décommenter).
- [x] **`board_to_fen` + `board_print`** — `@toi`
      Aller-retour FEN → Position → FEN identique pour les 6 positions de test.
- [x] **Génération pseudo-légale** — `@dev-C1` + `@dev-C2` — `src/movegen.c`
      Découper la PR par famille : pions (poussées, doubles, captures,
      promotions, prise en passant) / cavaliers+roi / glissantes / roques.
      **Une famille = une PR**, sinon la revue est impossible.
      Le squelette des deux boucles (sautante et glissante) est en commentaire
      en tête de `src/movegen.c`.
- [ ] **`board_do_move`** — `@dev-C1` — copy‑make, met à jour occupancy, droits
      de roque, case de prise en passant, compteurs, clé Zobrist ; renvoie
      `false` si le roi reste en échec. Avec le copy-make et une `Position`
      sans donnée dérivée, il n'y a qu'un seul tableau à mettre à jour.
- [x] **Harnais perft** — `@toi` — `src/perft.c` + `tests/perft_suite.c`
      `perft` et `perft_divide` sont déjà écrits et la suite de référence est en
      place ; le travail consiste à la faire passer, puis à vérifier les
      profondeurs lourdes avec `make perft ARGS=--heavy`.
- [x] **🎯 Jalon : `make perft ARGS=--heavy` vert sur toute la suite.**
- [x] Une fois le jalon atteint : **ajouter `make perft` à `.github/workflows/ci.yml`**
      — fait : la CI lance `make perft` après `make test`. Seules les profondeurs
      légères y tournent ; les lourdes (`ARGS=--heavy`) restent en local.

Debug de perft : quand un total est faux, on compare `go perft N` de notre
moteur avec celui de Stockfish sur la **même** position, on repère le coup dont
le compte diffère, on y descend, et on recommence. Trois niveaux suffisent
presque toujours à isoler la règle mal implémentée.
Valeurs de référence : <https://www.chessprogramming.org/Perft_Results>
(elles sont dans `tests/test_perft.c` — **on ne les modifie jamais** pour faire
passer un test).

---

## Phase 2 — Jouer une partie (parallélisable)

Dès que la phase 1 est mergée, ces trois chantiers sont indépendants.

- [x] **UCI complet** — `@toi` — `src/uci.c`
      `position fen ... moves ...`, parsing de `go wtime/btime/winc/binc/movestogo`
      → budget temps, `info depth/score/nodes/nps/pv`, `stop`, `setoption`.
      Test : rejouer un log UCI enregistré et vérifier les réponses.
- [ ] **Évaluation v1** — `@echecs` + `@toi` — `src/eval.c`
      Matériel (déjà là) + tables pièce‑case par phase de jeu, paire de fous,
      pions doublés/isolés/passés, sécurité du roi, mobilité.
      `@echecs` fournit les valeurs et les positions de test (« dans cette
      position les blancs sont mieux, le score doit être > 0 »), `@toi` câble.
- [ ] **Recherche v1** — `@dev-C2` — `src/search.c`
      Negamax + alpha‑beta, iterative deepening, gestion du temps,
      détection mat / pat / répétition / règle des 50 coups.
      Test : trouve un mat en 2 forcé à profondeur 4.
- [ ] **🎯 Jalon : le moteur joue une partie entière légale contre lui-même.**

---

## Phase 3 — Jouer correctement

- [x] Tri des coups : coup de la TT, captures par MVV‑LVA — `@dev-C2`
- [ ] Tri des coups : killer moves, history — `@dev-C2`
- [x] Recherche de quiescence (`movegen_captures`) — `@dev-C2`
- [ ] Table de transposition branchée dans la recherche — `@dev-C2`
- [ ] Élagages : null move, late move reduction, futility — `@dev-C2`
- [ ] Zobrist incrémental dans `board_do_move` (au lieu du recalcul) — `@dev-C1`
- [x] Détection de répétition via historique de clés — `@toi`
- [ ] Mesure de force : matchs contre une version antérieure avec
      `cutechess-cli`, Elo et intervalle de confiance — `@echecs`
- [ ] **🎯 Jalon : bat un humain à 1400.**

---

## Phase 4 — Optimisation (seulement avec des mesures à l'appui)

- [ ] Listes de pièces dans `Position` (éviter de parcourir les 64 cases) — `@dev-C1`
- [ ] Case du roi en cache plutôt que recherchée à chaque `board_in_check` — `@dev-C1`
- [ ] Éventuellement : passage à une représentation en bitboards, si et seulement
      si le profilage montre que le mailbox est le goulot — `@dev-C1`
- [ ] Profilage (`perf record` / `perf report`), identifier les vrais coûts
- [ ] Benchmark reproductible : nœuds/seconde sur un jeu fixe de positions
- [ ] Éventuellement : livre d'ouvertures, tables de finale, multithread

**Règle** : aucune PR d'optimisation sans un avant/après chiffré dans sa
description. « C'est plus rapide » n'est pas une mesure.

---

## Workflow git

### Branches

`main` est toujours compilable et `make test` y est vert. **On ne pousse jamais
directement sur `main`** (à protéger dans les réglages GitHub : PR obligatoire,
1 relecture, CI verte).

```
feat/<module>-<description>     feat/movegen-pawns, feat/board-fen-parser
fix/<module>-<description>      fix/movegen-ep-capture
perf/<module>-<description>     perf/movegen-piece-lists
docs/<description>              docs/c-primer
```

### Cycle d'une tâche

```bash
git switch main && git pull --rebase          # repartir d'un main à jour
git switch -c feat/board-fen-parser

# ... code ...
make && make test                             # AVANT de pousser, toujours

git add -p                                     # relis ton diff morceau par morceau
git commit -m "board: parse the FEN piece placement field"
git push -u origin feat/board-fen-parser
gh pr create --fill                            # ou l'interface web
```

Avant d'ouvrir la PR, si `main` a bougé :

```bash
git fetch origin
git rebase origin/main        # rebase, pas merge : l'historique reste lisible
make test                     # re-vérifier après rebase
git push --force-with-lease   # --force-with-lease, jamais --force
```

### Sortir une version

Les tags `vX.Y` servent à opposer deux binaires dans cutechess pour mesurer les
progrès. La procédure complète (tag, `make release`, release GitHub, où mettre
les Elo) est dans `docs/release.md`.

### Commits

Un commit = une idée. Message : `module: verbe à l'impératif, en anglais`.

```
board: parse the FEN castling-rights field
movegen: generate double pawn pushes
fix(movegen): allow en passant capture on rank 5
```

### Pull requests

- **Petites.** Cible : < 400 lignes modifiées. Une PR de 2 000 lignes n'est pas
  relue, elle est approuvée par fatigue.
- Description : ce que ça fait, comment c'est testé, ce qui reste à faire.
- **1 relecteur minimum**, CI verte, puis **squash merge** (un commit propre par
  fonctionnalité sur `main`).
- `@toi` : demande explicitement une relecture « C » sur tes premières PR — pas
  seulement « est-ce que c'est juste », mais « est-ce que c'est du C idiomatique ».
  C'est là que tu apprends le plus vite.

### Qui touche quoi (pour éviter les collisions)

Un fichier a un propriétaire par défaut pendant la phase 1 : on ne modifie pas
`src/movegen.c` si on n'est pas `@dev-C1`/`@dev-C2` — on ouvre une issue à la
place. Les headers de `include/` sont **gelés** : les changer casse le travail
des autres, donc ça se discute avant, à trois.

### Pourquoi la suite perft n'est pas dans `make test`

`make test` doit rester **vert sur `main` à tout moment**, puisque la CI
conditionne les merges. Or la phase 1 se découpe en PR (pions, puis cavaliers,
puis glissantes...) : entre deux PR, perft est faux *par construction*. Si perft
était dans `make test`, la CI serait rouge de la première PR movegen jusqu'au
jalon, et plus personne ne pourrait merger.

D'où deux cibles :
- `make test` — invariants rapides, **doit toujours passer**, dans la CI.
- `make perft` — le vrai test de correction, qu'on lance à la main pendant la
  phase 1, et qui rejoint la CI au jalon.

### Avant chaque PR

- [ ] `make` sans aucun warning (on est en `-Werror`)
- [ ] `make test` vert (et `make perft` si tu as touché à movegen/board)
- [ ] `make fmt` passé (évite les diffs de pur formatage)
- [ ] relu avec la checklist C de `docs/c-primer.md` §9
