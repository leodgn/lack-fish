# Le C pour quelqu'un qui vient de Java / Python / Rust

Tu connais déjà l'algorithmique et l'architecture des ordinateurs. Ce qui change
en C, ce n'est pas la façon de penser un programme, c'est **tout ce que le
langage ne fait pas pour toi**. Ce document liste exactement ça, dans l'ordre où
tu vas le rencontrer sur ce projet.

---

## 1. Le modèle de compilation (la chose qui surprend le plus)

En Java tu as `javac` + une JVM qui résout les noms au chargement. En Python
l'import est dynamique. En C, il y a **trois étapes séparées** et chacune a ses
messages d'erreur à elle.

```
foo.c ──[préprocesseur]──> foo.i ──[compilateur]──> foo.o ──┐
bar.c ──────── idem ────────────────────────────> bar.o ──┼──[linker]──> binaire
                                                            ┘
```

### Le préprocesseur

C'est du **copier-coller textuel**, avant toute analyse du langage. `#include "board.h"`
veut littéralement dire « colle ici le contenu de board.h ». D'où :

- **Les include guards.** Si `board.h` est inclus deux fois, tout est collé deux
  fois → « redefinition of ... ». D'où dans chaque header :
  ```c
  #ifndef LF_BOARD_H
  #define LF_BOARD_H
  ... /* contenu */
  #endif
  ```
  Si tu crées un header, tu copies ce motif. Toujours.
- `#define MAX_MOVES 256` n'est **pas** une constante typée, c'est du texte. Pour
  une vraie constante typée, préfère `enum` ou `static const int`.

### Compilateur : un `.c` à la fois

Le compilateur ne voit **qu'un seul fichier** `.c` (plus ses `#include`). Il ne
sait rien des autres. Donc si `search.c` appelle `eval_position()`, il faut qu'il
ait vu une **déclaration** avant. C'est tout le rôle des headers.

| | Déclaration (« ça existe, voici son type ») | Définition (« voici le code ») |
|---|---|---|
| fonction | `int eval_position(const Position *pos);` | `int eval_position(const Position *pos) { ... }` |
| où | dans le `.h` | dans le `.c`, **une seule fois** |

### Linker : il recolle les `.o`

Deux erreurs à reconnaître du premier coup d'œil :

- **`undefined reference to 'eval_position'`** → le linker a trouvé une
  déclaration mais aucune définition. Causes typiques : tu as écrit le `.h` mais
  pas encore le `.c` ; ou le `.o` n'est pas passé au linker ; ou faute de frappe
  dans le nom.
- **`multiple definition of 'foo'`** → tu as mis une définition dans un `.h`
  inclus par deux `.c`. Un header contient des déclarations, pas des
  définitions (exception : `static inline`, voir plus bas).

### `static` : deux sens totalement différents

```c
static const char PIECE_CHARS[] = "PNBRQKpnbrqk";  /* niveau fichier :      */
                                                   /* PRIVÉ au .c           */
                                                   /* (le `private` de Java)*/

void f(void) {
    static int compteur = 0;          /* dans une fonction : variable persistante */
    compteur++;                       /* conservée entre les appels               */
}
```

Le premier sens est celui que tu utiliseras tout le temps : **toute fonction ou
variable qui n'est pas dans un `.h` doit être `static`**. Ça évite les collisions
de noms entre modules et permet au compilateur d'optimiser.

Et `static inline` dans un header (comme `square_make` dans `types.h`) : ça
permet de mettre le corps de petites fonctions dans le `.h` sans provoquer de
`multiple definition`. C'est le motif C pour « fonction courte et rapide
partagée ».

> **Pas de namespaces en C.** D'où notre convention : chaque fonction publique
> est préfixée par son module — `board_from_fen`, `attacks_square`, `search_run`.

---

## 2. Pointeurs, et l'absence de références

Rust t'a déjà appris la distinction valeur / emprunt. En C, il ne reste que le
pointeur brut, et le compilateur ne vérifie **rien**.

```c
Position pos;
board_from_fen(&pos, FEN_START);   /* &pos : adresse de pos          */
                                   /* la fonction peut modifier pos  */

int f(const Position *pos) {       /* const Position * ≈ &Position en Rust */
    return pos->side_to_move;      /* p->champ == (*p).champ               */
}
```

Points qui comptent pour nous :

- **Passer par valeur copie.** `Position` fait ~200 octets ; `void f(Position p)`
  copie tout. On passe donc `const Position *` partout en lecture.
- **`const` correctness.** Mets `const` sur tout paramètre pointeur que tu ne
  modifies pas. Le compilateur devient ton allié : il refuse les modifications
  accidentelles. C'est gratuit, fais-le systématiquement.
- **Un tableau se dégrade en pointeur.** Quand tu écris `void f(int t[])`, le
  paramètre est en réalité un `int *`. Conséquence : **`sizeof` ne donne plus la
  taille du tableau** dans la fonction appelée, et il n'existe aucun `.length`.
  Il faut toujours passer la taille à part. C'est pour ça que `MoveList` est une
  struct avec un `count` — on ne se promène jamais avec un tableau nu.
- **Pas d'exception, pas d'`Option`.** On signale l'échec par la valeur de
  retour : `bool board_from_fen(...)` renvoie `false`, `tt_probe` renvoie
  `false`. **Teste toujours le retour.**

---

## 3. Mémoire : tu es le borrow checker

```
pile (stack)                         tas (heap)
- variables locales                  - malloc / free
- libérée automatiquement au return  - libérée quand TOI tu le dis
- rapide, taille limitée (~8 Mo)     - grande
```

Les trois fautes classiques :

```c
Position *bug(void) {
    Position pos;      /* sur la pile    */
    return &pos;       /* BUG : pos meurt ici, l'adresse ne vaut plus rien */
}

char *buf = malloc(100);
free(buf);
buf[0] = 'x';          /* BUG : use-after-free */
free(buf);             /* BUG : double free    */
```

**Bonne nouvelle pour ce projet** : un moteur d'échecs n'a presque pas besoin du
tas. Le plateau est un tableau de taille fixe **dans** la struct `Position`, les
`MoveList` sont des tableaux de taille fixe sur la pile, et les positions sont
copiées (copy-make). Le **seul** `malloc` du
projet est la table de transposition (`tt_init` dans `src/tt.c`). Un seul endroit
à surveiller, c'est voulu.

Et pour les 5 % de cas où tu te trompes quand même : `make debug` active
**AddressSanitizer**, qui t'affiche la ligne exacte du use-after-free ou du
dépassement de tableau. On n'a pas valgrind sur cette machine, les sanitizers
sont meilleurs de toute façon.

---

## 4. L'undefined behavior (UB), et le piège n°1 des échecs

En Java, `tab[100]` sur un tableau de 10 lève une `ArrayIndexOutOfBoundsException`.
En C, ça lit une mémoire quelconque, ou ça marche aujourd'hui et plus demain, ou
le compilateur **supprime ton code** parce qu'il a le droit de supposer que l'UB
n'arrive jamais. Un bug peut disparaître quand tu passes de `-O0` à `-O3`.

UB que tu croiseras ici :

- **Variable non initialisée.** `int x; if (x > 0)` → valeur indéterminée.
  Initialise toujours : `int x = 0;`, `Position pos = {0};`.
- **Hors bornes**, y compris `tab[-1]` et `tab[taille]`.
- **Débordement signé.** `INT_MAX + 1` est de l'UB. En non-signé, ça boucle
  proprement (et c'est défini).
- **Mélange signé / non signé.** C'est le piège de *notre* représentation.
  `Square` est un `uint8_t`, mais les offsets de direction sont des `int`
  négatifs (`-21`, `-10`...). En C, une opération entre les deux **convertit le
  signé vers le non signé**, donc `(Square)(21 - 21 - 1)` ne vaut pas `-1` mais
  `255`. Et `board[255]` est hors du tableau de 120 cases.

  ```c
  Square sq = SQ_A1;        // 21
  board[sq - 30];           // DANGER : 21 - 30 devient 247, pas -9
  board[square_offset(sq, -30)];  // le calcul se fait en int, puis on cast
  ```

  C'est pour ça que `square_offset()` existe et fait `(int)sq + offset` : le
  calcul se fait en `int`, et la bordure garantit que le résultat d'un
  déplacement **d'un seul pas** depuis une case réelle reste dans `[0, 119]`.
  Si tu composes plusieurs pas sans tester `OFFBOARD` entre temps, cette
  garantie tombe.

- **Lecture hors bornes de `board[]`.** Le corollaire : la bordure ne te protège
  que si tu testes `OFFBOARD` **à chaque pas** d'un rayon. Si tu continues après
  une sentinelle, tu sors du tableau — et là, ASan t'arrête net avec la ligne
  exacte. C'est précisément le genre de bug qu'on ne veut pas chercher à la main.

## 5. Le mailbox 10x12 : la représentation du plateau

C'est le cœur du moteur, et c'est aussi la partie la plus liée à ton cours
d'architecture : on choisit une disposition mémoire telle que la question
« suis-je sorti du plateau ? » devienne une simple lecture de tableau, au lieu
d'un calcul.

Le plateau est **un tableau de 120 cases** : 12 rangées de 10 colonnes, dont les
64 cases réelles sont entourées d'une bordure marquée `OFFBOARD`.

```
   110 ... 119      <- bordure (2 rangées, car le cavalier saute 2 rangées)
   100 ... 109      <- bordure
    90 | 91 ... 98 | 99     rangée 8   (a8 = 91)
    ...
    20 | 21 ... 28 | 29     rangée 1   (a1 = 21)
    10 ...  19      <- bordure
     0 ...   9      <- bordure
```

Une case se calcule avec `square_make(file, rank)` = `(rank + 2) * 10 + file + 1`.

**Pourquoi 10 colonnes et non 8.** Dans un tableau de 8×8, un cavalier en h1
(case 7) avec l'offset « +1 rangée, +2 colonnes » (+10) atterrit sur la case 17,
c'est-à-dire b3. L'index est valide, dans les bornes, aucune lecture mémoire
fautive : **rien ne détecte** que la pièce a traversé le bord droit et resurgi à
gauche. Il faudrait écrire un test de débordement de colonne pour chaque
direction de chaque pièce, et en oublier un seul fausse perft.

Avec la bordure, toute sortie atterrit sur une sentinelle, et le test devient
unique et identique partout :

```c
if (pos->board[sq + offset] == OFFBOARD) continue;
```

**Pourquoi une seule colonne de bordure suffit** alors que le cavalier déborde de
2 colonnes : parce que l'index `-1` d'une rangée est l'index `9` de la rangée
précédente, qui est justement une case de bordure. Le débordement « fait le
tour » et tombe quand même sur une sentinelle. En revanche il faut **2 rangées**
de bordure en haut et en bas, puisque le cavalier saute 2 rangées.

### Les offsets

```c
+1   une colonne à droite        +10  une rangée vers le haut
+11  diagonale haut-droite       +9   diagonale haut-gauche
```

Tout le reste s'en déduit (`src/attacks.c`) :

```c
cavalier : ±8, ±12, ±19, ±21        (= ±(10±2) et ±(20±1))
roi      : ±1, ±9, ±10, ±11
fou      : ±9, ±11                  (rayons)
tour     : ±1, ±10                  (rayons)
```

### Les deux boucles à connaître

Pièce sautante (cavalier, roi) — on teste chaque destination :

```c
for (int d = 0; d < 8; d++) {
    Square to = square_offset(from, DIR_KNIGHT[d]);
    if (pos->board[to] == OFFBOARD) continue;
    ...
}
```

Pièce glissante (fou, tour, dame) — on suit le rayon, et **la condition d'arrêt
du rayon *est* le test de bord** :

```c
for (int d = 0; d < 4; d++) {
    const int dir = DIR_ROOK[d];
    for (Square to = square_offset(from, dir);; to = square_offset(to, dir)) {
        Piece target = pos->board[to];
        if (target == OFFBOARD) break;          // sortie du plateau
        if (target == EMPTY) { /* coup simple */ continue; }
        if (piece_color(target) != us) { /* capture */ }
        break;                                   // une pièce bloque le rayon
    }
}
```

C'est tout. Pas d'arithmétique de colonnes, pas de cas particulier aux bords.

### Le contenu d'une case

Un seul octet encode la pièce **et** sa couleur (`EMPTY`, `W_PAWN`...`B_KING`,
`OFFBOARD`), avec des accesseurs dans `types.h` : `piece_color`, `piece_type`,
`piece_make`, `piece_is_real`. Ne compare jamais à la main : `piece_type(p) == ROOK`
est lisible, `p == 4 || p == 10` ne l'est pas.

### Ce que ça coûte

Les cases vont de 0 à 119, donc elles ne tiennent plus sur 6 bits : `Move` est
un `uint32_t` (8 bits de départ, 8 d'arrivée, 4 de flags) au lieu d'un
`uint16_t`. Et un mailbox est plus lent qu'une représentation en bitboards,
parce que compter le matériel ou trouver toutes les pièces d'un type demande de
parcourir les 64 cases au lieu d'une instruction `POPCNT`. On l'accepte
sciemment : la phase 1 vise un perft **juste**, pas rapide.

## 6. Chaînes de caractères

Il n'y a pas de type `String`. Une chaîne C est un `char[]` terminé par un octet
`'\0'`. La longueur n'est **pas** stockée : `strlen` parcourt jusqu'au `'\0'`.

Tu vas écrire le parseur FEN et la boucle UCI, donc c'est ton terrain :

```c
char line[8192];
fgets(line, sizeof line, stdin);        /* lit une ligne, garde le '\n'       */
line[strcspn(line, "\r\n")] = '\0';     /* coupe le retour à la ligne         */

strcmp(a, b) == 0                       /* égalité (pas `a == b` !)           */
strncmp(line, "position", 8) == 0       /* comparaison de préfixe             */
strtok(s, " ")                          /* découpe en place, MODIFIE s        */
sscanf(s, "%d", &n)                     /* parse                              */
snprintf(buf, sizeof buf, "%d", n)      /* écrit SANS déborder — jamais sprintf */
```

Règles de survie :
- **Jamais `strcpy`, `strcat`, `sprintf`, `gets`.** Leurs versions bornées :
  `snprintf`, et pour copier, `snprintf(dst, sizeof dst, "%s", src)`.
- Passe toujours `sizeof buf` quand une fonction prend une taille.
- `strtok` modifie la chaîne qu'on lui donne et garde un état global — pratique
  mais traître ; ne l'utilise pas sur un littéral (`"abc"` est en lecture seule)
  ni sur deux découpages imbriqués.

---

## 7. Le piège d'E/S qui fait perdre deux heures

Quand `stdout` est un tuyau (une interface d'échecs, `cutechess-cli`), la libc
bufferise par blocs de 4 Ko au lieu de ligne par ligne. Ton `printf("uciok\n")`
reste en mémoire, l'interface attend, le moteur a l'air planté. C'est le bug
numéro un des moteurs débutants.

D'où, dans `src/main.c` :

```c
setvbuf(stdout, NULL, _IONBF, 0);   /* zéro buffer sur stdout */
```

(L'alternative est `fflush(stdout)` après chaque réponse.)

---

## 8. Débogage

```bash
make debug                  # ASan + UBSan + symboles
gdb ./build/lack-fish-debug
```

Dans gdb, les cinq commandes qui suffisent 95 % du temps :

| commande | effet |
|---|---|
| `break board.c:42` | point d'arrêt |
| `run` | lance |
| `bt` | pile d'appels (où ça a crashé) |
| `p pos->side_to_move` | affiche une expression |
| `n` / `s` / `c` | ligne suivante / entre dans la fonction / continue |

Si le binaire est compilé avec ASan, un dépassement de tableau s'arrête tout seul
avec un rapport lisible, sans gdb.

---

## 9. Récapitulatif : la checklist C

Avant d'ouvrir une PR, relis ton diff avec cette liste :

- [ ] Chaque variable est initialisée à la déclaration.
- [ ] Tout déplacement teste `OFFBOARD` avant de lire la case.
- [ ] Les offsets signés passent par `square_offset()`, jamais par `sq + off` brut.
- [ ] Les paramètres pointeurs non modifiés sont `const`.
- [ ] Les fonctions/variables non déclarées dans un `.h` sont `static`.
- [ ] Tout nouveau header a son include guard `LF_<NOM>_H`.
- [ ] Toute fonction qui peut échouer a son retour testé.
- [ ] Aucun `strcpy` / `sprintf` / `strcat` ; `snprintf` avec `sizeof`.
- [ ] `make` passe (donc zéro warning, on est en `-Werror`) et `make test` est vert.

---

## Pour aller plus loin

- *The C Programming Language* (K&R), 2e éd. — court, et le chapitre 5
  (pointeurs) est toujours la meilleure explication qui existe.
- [chessprogramming.org](https://www.chessprogramming.org) — la référence du
  domaine : bitboards, magic bitboards, alpha-beta, perft.
- [Perft Results](https://www.chessprogramming.org/Perft_Results) — les nombres
  de référence contre lesquels on teste la génération de coups.
- [10x12 Board](https://www.chessprogramming.org/10x12_Board) — notre
  représentation, avec les tables d'offsets d'origine.
