#!/bin/sh
# names.sh FOLDER : for Intel. The pieces of the program point at the names of functions (for crash reports) by their distance, also at those in other
# pieces, and the assembler for Intel Macs can not write that down. So every piece gets its own copy of the names it uses.
set -eu
cd "$1"
grep -h '^@\.fn_[0-9a-f]* = hidden unnamed_addr constant' *.ll > names.txt
for f in *.ll; do
    awk 'NR==FNR{n[$1]=$0;next} /^@\.fn_[0-9a-f]* = external hidden constant/&&($1 in n){s=n[$1];sub(/ = hidden /," = internal ",s);print s;next} /^@\.fn_[0-9a-f]* = hidden unnamed_addr constant/{sub(/ = hidden /," = internal ")} {print}' names.txt "$f" > "$f.new"
    mv "$f.new" "$f"
done
rm names.txt
# Three functions that ask about a file have another name on Intel: the old one stands for a layout from before 2007, and size, kind and date of every file came out wrong. So no font was found there.
for f in *.ll; do perl -pi -e 's/\@(fstat|lstat|fstatat)(?![\w.\$-])/\@"$1\$INODE64"/g' "$f"; done
