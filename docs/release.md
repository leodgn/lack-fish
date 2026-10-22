# Sortir une version

Le but des versions n'est pas de « publier » quoi que ce soit : personne
n'installe lack-fish. C'est de pouvoir **mesurer les progrès**. Un gain de force
se mesure en opposant deux binaires dans cutechess, donc il faut pouvoir, dans
trois semaines, remettre la main sur le binaire exact qui a joué un PGN donné.

D'où trois objets distincts, qu'il ne faut pas confondre :

| Objet | Rôle | Mutable ? |
|---|---|---|
| le **tag git** (`v0.1`) | l'identité : quel code | non, jamais réécrit |
| le **binaire archivé** (`releases/lack-fish-v0.1`) | ce qui joue dans cutechess | non |
| les **notes de release GitHub** | les mesures (Elo, PGN, conditions) | oui, éditables |

C'est pour ça que les scores Elo ne vont **pas** dans le message du tag : au
moment où tu poses le tag, le binaire n'existe pas encore, tu ne peux donc rien
avoir mesuré. Et un tag déjà poussé ne se réécrit pas.

## La procédure

Tu es sur `main`, à jour, avec une nouvelle version prête.

```bash
# 1. Arbre PROPRE et main a jour. Non negociable : voir "--dirty" plus bas.
git switch main && git pull --rebase
git status            # doit etre vide

# 2. Verifier. Si l'un echoue, on ne sort pas de version.
make && make test && make perft && make fmt-check
make perft ARGS=--heavy     # plus lent, mais c'est une sortie de version

# 3. Poser le tag annote. Le message dit CE QUI A CHANGE, pas la force.
git tag -a v0.2 -m "alpha-beta + approfondissement iteratif"
git push origin v0.2

# 4. Archiver le binaire. A FAIRE APRES le tag : la chaine de version est lue
#    au moment de la compilation.
make release          # -> releases/lack-fish-v0.2
printf 'uci\nquit\n' | ./releases/lack-fish-v0.2 | grep '^id name'
#    doit afficher exactement : id name lack-fish v0.2
#    s'il y a un suffixe (-dirty, -3-gabc1234), l'etape 1 ou 3 a ete sautee

# 5. Creer la release GitHub et y attacher le binaire.
gh release create v0.2 --verify-tag \
  --title "v0.2 - alpha-beta" \
  --notes "Ce qui change : ... / Force : pas encore mesuree." \
  releases/lack-fish-v0.2
```

Deux pièges sur la dernière commande :

- `gh release upload` ne marche que sur une release **qui existe déjà**. Un tag
  git n'est pas une release GitHub. La première fois, c'est `create`.
- `--verify-tag` fait échouer la commande si le tag n'a pas été poussé, au lieu
  d'en créer un silencieusement à côté.

## Mesurer, puis compléter les notes

Les notes sont le seul des trois objets qui soit éditable, donc c'est là que
vont les mesures, une fois faites :

```bash
cutechess-cli \
  -engine conf=lack-fish-v0.2 \
  -engine conf=lack-fish-v0.1 \
  -each tc=10+0.1 \
  -openings file=books/8moves_v3.pgn format=pgn order=random \
  -games 2 -repeat 2 -rounds 100 \
  -concurrency 8 -ratinginterval 20 \
  -pgnout releases/v0.2-vs-v0.1.pgn

gh release edit v0.2 --notes "... / Force : +85 Elo (+-25) sur 200 parties vs v0.1."
```

`-openings ... order=random` n'est pas optionnel : le moteur est strictement
déterministe et n'a pas de livre. Sans positions de départ variées, les deux
moteurs rejouent la même partie à chaque ronde, et le score vaut 0 % ou 100 %
sans rien dire de la force.

Pour que cutechess connaisse une version, ajoute-la une fois dans
*Tools → Settings → Engines* (protocole UCI, chemin vers `releases/`). Elle est
alors utilisable en ligne de commande avec `-engine conf=<nom>`. Fais pointer
l'entrée sur un binaire de `releases/`, jamais sur `build/lack-fish` : celui-là
change de sens à chaque `make`.

## Pourquoi `releases/` est dans `.gitignore`

Un binaire est reconstructible depuis son tag (`git checkout v0.1 && make
release`), il n'est donc pas une source de vérité. Et git garde les binaires
pour toujours : chaque version committée gonflerait le dépôt définitivement,
sans qu'on puisse l'en retirer. La diffusion passe par les releases GitHub, qui
sont faites pour ça.

En revanche `releases/` est **hors de `build/`**, pour que `make clean`
n'efface pas des binaires dont tout l'intérêt est de survivre des mois.

## Le garde-fou `--dirty`

`make` compile la sortie de `git describe --tags --always --dirty` dans le
binaire, qui sait ainsi se nommer dans `id name`. Compilé avec des modifications
non committées, il s'annonce `v0.1-dirty` : la mesure n'est pas reproductible,
et le PGN le dit.

Ce garde-fou a une limite à connaître : `--dirty` ne voit que les fichiers
**suivis par git**. Un fichier jamais ajouté ne salit pas l'arbre.
