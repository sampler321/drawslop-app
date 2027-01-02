# exports every drawing in /tmp/in/*.slop
cd /tmp/in; mkdir -p /tmp/shots; echo "wait 90000" > w.txt
one() { n=${1%.slop}; T=$(mktemp -d); mkdir $T/home $T/data; cp $n.slop $T/data/autosave.slop
S='{"kind":%s,"scale":0.5,"dpi":300,"quality":0.9,"area":0,"one":false,"paper":true,"sheet":false,"how":1,"page":0,"hidden":false,"both":true,"more":false,"strokes":true,"twin":false,"look":1}\t%s\n'
{ printf "$S" 0 /tmp/shots/$n.png; case $n in p*) ;; *) printf "$S" 2 /tmp/shots/$n.svg; printf "$S" 3 /tmp/shots/$n.pdf;; esac; printf "$S" 6 /tmp/shots/$n.psd; } > $T/data/export.txt
HOME=$T/home DS_DATA=$T/data DS_SIZE=640x400x1 DS_SCRIPT=w.txt LIBGL_ALWAYS_SOFTWARE=1 timeout 400 /tmp/q/target/linux/drawslop > /tmp/shots/$n.log 2>&1 || echo "$n ended $?"; rm -rf $T; }
ls *.slop | { i=0; while read f; do one $f & i=$((i+1)); [ $((i%4)) = 0 ] && wait; done; wait; }
cd /tmp/shots; sha256sum *.svg *.pdf *.psd > sums.txt; rm -f *.svg *.pdf *.psd; ls | wc -l
