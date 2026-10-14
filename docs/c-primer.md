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
static Bitboard knight_attacks[64];   /* au niveau fichier : PRIVÉ au .c       */
                                      /* (l'équivalent du `private` Java)       */

void f(void) {
    static int compteur = 0;          /* dans une fonction : variable persistante */
    compteur++;                       /* conservée entre les appels               */
}
```

Le premier sens est celui que tu utiliseras tout le temps : **toute fonction ou
variable qui n'est pas dans un `.h` doit être `static`**. Ça évite les collisions
de noms entre modules et permet au compilateur d'optimiser.

Et `static inline` dans un header (comme `bb_popcount` dans `bitboard.h`) : ça
permet de mettre le corps de petites fonctions dans le `.h` sans provoquer de
`multiple definition`. C'est le motif C pour « fonction courte et rapide
partagée ».

> **Pas de namespaces en C.** D'où notre convention : chaque fonction publique
> est préfixée par son module — `board_from_fen`, `bb_popcount`, `search_run`.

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
tas. Les bitboards sont des `uint64_t`, les `MoveList` sont des tableaux de
taille fixe sur la pile, les positions sont copiées. Le **seul** `malloc` du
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
- **Décalage ≥ la largeur du type.** C'est **le** piège du projet :

  ```c
  Bitboard b = 1 << 40;     /* FAUX : `1` est un int (32 bits) → UB      */
  Bitboard b = 1ULL << 40;  /* JUSTE : 1ULL est un unsigned long long    */
  ```

  C'est insidieux : `1 << 20` marche, le bug ne se déclenche qu'à partir de la
  case 32, donc ton moteur jouera correctement... jusqu'au moment où il touche
  les quatre rangées du haut. **Dans tout ce projet, un décalage sur bitboard
  s'écrit `1ULL << sq`.** `bitboard.h` fournit `bb_square(sq)` pour ne pas y
  penser.

  UBSan (dans `make debug`) attrape exactement ça au runtime.

---

## 5. Manipulation de bits : le cœur du moteur

Un bitboard = un `uint64_t` = 64 cases = 1 bit par case. « Où sont les cavaliers
blancs » tient dans un registre, et une question comme « quelles cases les pions
blancs attaquent-ils » devient deux décalages et un `|`. C'est directement ton
cours d'architecture.

```c
b & mask     /* intersection                      */
b | mask     /* union                             */
b ^ mask     /* différence symétrique (bascule)   */
~b           /* complément                        */
b << 8       /* décale d'une rangée vers le haut  */
b >> 1       /* décale d'une colonne vers la... voir plus bas */
```

**Attention au bord.** `b << 1` décale d'une colonne vers la droite, mais ce qui
sortait en h déborde sur la colonne a de la rangée suivante : le bitboard est un
tableau 8×8 aplati, pas un tore. D'où les masques de type
`(b & ~FILE_A_BB) >> 1`.

Les builtins GCC/Clang (instructions machine POPCNT / TZCNT) :

```c
__builtin_popcountll(b)   /* nombre de bits à 1  -> bb_popcount  */
__builtin_ctzll(b)        /* index du bit de poids faible (b != 0) -> bb_lsb */
```

D'où l'idiome le plus fréquent de tout le code, l'itération sur les pièces :

```c
Bitboard cavaliers = pos->pieces[WHITE][KNIGHT];
while (cavaliers) {
    Square sq = bb_pop_lsb(&cavaliers);   /* retire et renvoie le bit bas */
    ...                                   /* traite la case sq            */
}
```

`b &= b - 1` efface le bit de poids faible : vérifie-le à la main sur `0b1100`,
ça vaut la peine de le comprendre une fois.

---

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
- [ ] Tout décalage sur bitboard utilise `1ULL`, pas `1`.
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
