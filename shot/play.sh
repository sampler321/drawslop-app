
tap() { printf '10 0 1 0 %s %s 0\n1 0 1 0 %s %s .5\n3 0 1 0 %s %s .5\nwait 600\n' $1 $2 $1 $2 $1 $2; }
drag() { printf '10 0 0 0 %s %s 0\n1 0 0 0 %s %s .5\n' $1 $2 $1 $2; for i in 1 2 3 4 5 6 7 8; do printf '2 0 0 0 %s %s .5\n' $(($1+($3-$1)*i/8)) $(($2+($4-$2)*i/8)); done; printf '3 0 0 0 %s %s .5\nwait 500\n' $3 $4; }
draw() { printf '1 0 1 0 %s %s .3\n' $1 $2; for i in 1 2 3 4 5 6 7 8 9 10 11 12; do printf '2 0 1 0 %s %s .7\n' $(($1+($3-$1)*i/12)) $(($2+($4-$2)*i/12)); done; printf '3 0 1 0 %s %s .4\nwait 500\n' $3 $4; }
key() { printf '5 0 0 0 0 0 0 %s\n6 0 0 0 0 0 0 %s\nwait 500\n' $1 $1; }
pause() { echo "wait $1"; }
snap() { echo "snap $T/$1.png"; echo "wait 600"; }
cd /tmp/q; T=$(mktemp -d); mkdir -p $T/d; [ -f /tmp/in/open.slop ] && cp /tmp/in/open.slop $T/d/autosave.slop
{ echo "wait 2500"; . /tmp/in/play.in; } > $T/s
HOME=$T DS_DATA=$T/d DS_SIZE=$1 DS_SCRIPT=$T/s LIBGL_ALWAYS_SOFTWARE=1 timeout 900 target/linux/drawslop > $T/log.txt 2>&1; echo "ended $?"; rm -rf /tmp/shots; mkdir /tmp/shots; cp $T/*.png $T/log.txt /tmp/shots/ 2>/dev/null; rm -rf $T
