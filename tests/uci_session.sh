#!/bin/sh
# uci_session.sh -- rejoue une session UCI sur le vrai binaire et verifie les
# reponses. Complement de tests/test_uci.c, qui teste la logique sans
# processus : ici on verifie la boucle elle-meme, le dialogue et le fait que
# le moteur rende toujours la main.
#
# Hors de `make test` (il faut lancer un processus et un binaire construit).
#   usage : make && sh tests/uci_session.sh [chemin/du/binaire]
#
# ON NE VERIFIE QUE CE QUI EST STABLE. Pas `bestmove`, pas les lignes `info`
# de score : la recherche est encore un stub (phase 2, @dev-C2) et ses
# sorties changeront. Un test qui s'appuie dessus serait rouge le jour ou la
# vraie recherche arrive, alors que rien n'aurait casse.

set -u
ENGINE="${1:-./build/lack-fish}"
fail=0
run=0
skipped=0

[ -x "$ENGINE" ] || { echo "binaire introuvable : $ENGINE (lancer make)"; exit 1; }

# check <description> <commandes> <motif attendu dans la sortie>
check() {
  run=$((run + 1))
  out=$(printf '%b' "$2" | timeout 10 "$ENGINE" 2>&1)
  if [ $? -eq 124 ]; then
    echo "  FAIL $1 : le moteur n'a pas rendu la main (timeout)"
    fail=$((fail + 1))
    return
  fi
  if printf '%s' "$out" | grep -qE "$3"; then
    echo "  ok   $1"
  else
    echo "  FAIL $1 : attendu /$3/, obtenu :"
    printf '%s\n' "$out" | sed 's/^/         /'
    fail=$((fail + 1))
  fi
}

# check_not <description> <commandes> <motif qui NE DOIT PAS sortir>
check_not() {
  run=$((run + 1))
  out=$(printf '%b' "$2" | timeout 10 "$ENGINE" 2>&1)
  if [ $? -eq 124 ]; then
    echo "  FAIL $1 : le moteur n'a pas rendu la main (timeout)"
    fail=$((fail + 1))
    return
  fi
  if printf '%s' "$out" | grep -qE "$3"; then
    echo "  FAIL $1 : /$3/ ne devait pas sortir, obtenu :"
    printf '%s\n' "$out" | sed 's/^/         /'
    fail=$((fail + 1))
  else
    echo "  ok   $1"
  fi
}

# Comme check, mais pour les lignes info : elles sont emises par le rappel
# on_iteration, que seul l'approfondissement iteratif appelle. Tant que
# search_run est le stub de phase 2 (@dev-C2), uci_info n'est jamais appelee
# et ces verifications ne mesurent rien. Elles s'activeront d'elles-memes.
check_search_info() {
  if [ "$HAS_SEARCH_INFO" = no ]; then
    skipped=$((skipped + 1))
    echo "  skip $1 (la recherche n'appelle pas encore on_iteration)"
    return
  fi
  check "$@"
}

# La recherche rapporte-t-elle ses iterations ? Elle le fait en appelant le
# rappel on_iteration de SearchLimits, ce que le stub de phase 2 ne fait pas.
# Sans lui, uci_info n'est jamais appelee et aucune ligne info ne sort.
if printf 'position startpos\ngo depth 2\nquit\n' | timeout 10 "$ENGINE" 2>&1 |
   grep -qE '^info .*nps [0-9]+'; then
  HAS_SEARCH_INFO=yes
else
  HAS_SEARCH_INFO=no
fi

echo "== session UCI sur $ENGINE =="

# -- poignee de main ---------------------------------------------------------
check "uci repond uciok"            'uci\nquit\n'              '^uciok$'
check "uci annonce le nom"          'uci\nquit\n'              '^id name '
check "uci annonce l auteur"        'uci\nquit\n'              '^id author '
check "isready repond readyok"      'isready\nquit\n'          '^readyok$'
check "isready apres uci"           'uci\nisready\nquit\n'     '^readyok$'

# -- commandes inconnues : ignorees, jamais fatales --------------------------
check "commande inconnue ignoree"   'bonjour\nisready\nquit\n' '^readyok$'
check "ligne vide ignoree"          '\nisready\nquit\n'        '^readyok$'
check "fin de flux sans quit"       'isready\n'                '^readyok$'

# -- position + perft : des nombres verifiables ------------------------------
check "perft 1 depart"              'position startpos\ngo perft 1\nquit\n'  'Nodes searched: 20$'
check "perft 3 depart"              'position startpos\ngo perft 3\nquit\n'  'Nodes searched: 8902$'
check "position fen + perft"        'position fen r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1\ngo perft 2\nquit\n' 'Nodes searched: 2039$'
check "moves appliques"             'position startpos moves e2e4 e7e5\ngo perft 1\nquit\n' 'Nodes searched: 29$'
check "ucinewgame remet a zero"     'position startpos moves e2e4\nucinewgame\ngo perft 1\nquit\n' 'Nodes searched: 20$'
check "coup illegal signale"        'position startpos moves e2e5\nquit\n' '^info string unknown move e2e5$'

# -- go : toutes les formes doivent rendre un bestmove -----------------------
check "go depth rend un bestmove"   'position startpos\ngo depth 1\nquit\n'      '^bestmove [a-h][1-8][a-h][1-8]'
check "go movetime rend un coup"    'position startpos\ngo movetime 50\nquit\n'  '^bestmove '
check "go pendule rend un coup"     'position startpos\ngo wtime 10000 btime 10000 winc 100 binc 100\nquit\n' '^bestmove '
check "go nu rend un coup"          'position startpos\ngo\nquit\n'              '^bestmove '
check "go searchmoves ne casse pas" 'position startpos\ngo searchmoves e2e4 depth 1\nquit\n' '^bestmove '

# -- affichage de debug ------------------------------------------------------
check "d affiche le plateau"        'position startpos\nd\nquit\n'  'rnbqkbnr'
check "d affiche le trait"          'position startpos\nd\nquit\n'  'trait: blancs'

# ===========================================================================
# OPTIONS ET LIGNES INFO (item UCI de TODO.md:124)
#
# setoption est implemente et verifie ici. Les lignes info le sont aussi
# cote UCI, mais elles ne peuvent pas etre observees : elles sortent du
# rappel on_iteration, que seul l'approfondissement iteratif de @dev-C2
# appellera. Elles sont donc sautees, et s'activeront d'elles-memes au merge.
# ===========================================================================
echo

# -- setoption + annonce des options ----------------------------------------
# Une interface ne propose que les options que le moteur ANNONCE en reponse a
# "uci". Sans la ligne `option name ...`, personne ne peut regler le Hash.
check "uci annonce l option Hash"   'uci\nquit\n'  '^option name Hash type spin'
# Les VALEURS, pas juste la forme : 'min [0-9]+ max [0-9]+' acceptait
# "min 1024 max 1", ce qui a laisse passer une inversion des arguments.
check "annonce les bornes du Hash"  'uci\nquit\n'  '^option name Hash type spin default 64 min 1 max 1024$'

# setoption ne doit pas planter, et doit appeler tt_init.
check "setoption Hash puis isready" 'uci\nsetoption name Hash value 128\nisready\nquit\n' '^readyok$'
# Un nom d'option inconnu est ignore, comme toute commande inconnue.
check "setoption inconnue ignoree"  'setoption name Zorglub value 3\nisready\nquit\n'      '^readyok$'
# Le nom d'une option peut contenir des espaces : c'est ` value ` qui coupe.
check "setoption nom a espaces"     'setoption name Clear Hash\nisready\nquit\n'           '^readyok$'

# -- lignes info completes --------------------------------------------------
# Aujourd'hui on sort "info depth N score cp N nodes N". Il manque nps, time
# et pv. L'interface s'en sert pour afficher la reflexion du moteur.
check_search_info "info donne nps"              'position startpos\ngo depth 2\nquit\n'  '^info .*\bnps [0-9]+'
check_search_info "info donne time"             'position startpos\ngo depth 2\nquit\n'  '^info .*\btime [0-9]+'
check_search_info "info donne une pv"           'position startpos\ngo depth 2\nquit\n'  '^info .*\bpv [a-h][1-8][a-h][1-8]'
# La pv doit etre le DERNIER champ de la ligne : elle est de longueur
# variable, donc tout champ place apres serait illisible.
check_search_info "pv en dernier sur la ligne"  'position startpos\ngo depth 2\nquit\n'  'pv ([a-h][1-8][a-h][1-8][qrbn]? ?)+$'
# Une ligne info par profondeur terminee, pas une seule a la fin.
check_search_info "une ligne info par profondeur" 'position startpos\ngo depth 3\nquit\n' '^info depth 3'

# -- stop -------------------------------------------------------------------
# ATTENTION : ce cas passera pour une MAUVAISE raison tant que la recherche
# est un stub (elle rend la main immediatement, donc un bestmove sort quoi
# qu'il arrive). Il ne devient significatif qu'avec la vraie recherche de
# @dev-C2, et il faudra d'abord trancher l'architecture : aujourd'hui
# uci_loop est bloque dans search_run et ne lit pas stdin, donc "stop"
# n'est traite qu'apres la fin de la recherche. Voir search.h.
check "stop interrompt go infinite" 'position startpos\ngo infinite\nstop\nquit\n' '^bestmove '

# Un "stop" arrive apres la fin de la recherche (le cas NORMAL en mono-fil :
# stdin n'est relu qu'au retour de search_run) ne doit pas condamner les
# recherches suivantes. Le drapeau restait leve et le moteur ne rendait plus
# que des "bestmove 0000", coup illegal pour l'arbitre.
check_not "un go apres stop rend un coup" \
  'position startpos\ngo movetime 50\nstop\nposition startpos moves e2e4\ngo movetime 50\nquit\n' \
  '^bestmove 0000'

# -- score mate -------------------------------------------------------------
# "score cp" ne convient pas pour un mat : le protocole veut "score mate N",
# N en COUPS et negatif si c'est nous qui sommes mates. Depend de la vraie
# recherche (@dev-C2) : mat en 1, les blancs jouent Dh7#.
check_search_info "score mate sur un mat en 1"  'position fen 6k1/5ppp/8/8/8/8/8/R5K1 w - - 0 1\ngo depth 3\nquit\n' '^info .*score mate [0-9]+'

echo
if [ "$skipped" -gt 0 ]; then
  echo "$run verifications, $fail echecs, $skipped sautees"
  echo "   (rappel de recherche on_iteration : $HAS_SEARCH_INFO)"
else
  echo "$run verifications, $fail echecs"
fi
exit $((fail == 0 ? 0 : 1))
