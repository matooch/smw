# ow-runs.sh SRC OUT ; reads "name frame args|ENV..." lines on stdin and runs all at once, each in its own folder.
R=$1; B=$2; export SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy; mkdir -p $B
while read -r d f rest; do [ -z "$d" ] && continue; mkdir -p $B/$d/assets $B/$d/saves
 [ -z "$KEEP" ] && [ -d $B/$d/saves/ow_1234 ] && mv $B/$d/saves/ow_1234 $B/$d/saves/old_$$_$RANDOM
 for x in smw smw_assets.dat smw.ini; do ln -sf $R/$x $B/$d/$x; done; for x in $R/assets/*.dat; do ln -sf $x $B/$d/assets/; done
 envs=$(echo "$rest" | sed 's/|.*//'); args=$(echo "$rest" | sed -n 's/.*|//p'); case $rest in *\|*) ;; *) args="--open-world 1234";; esac
 (cd $B/$d && env $envs SMW_SHOT=$f:$B/$d.bmp:quit perl -e 'alarm 110; exec @ARGV' ./smw $args > $B/$d.log 2>&1; [ -f $B/$d.bmp ] && command -v sips >/dev/null && sips -s format png $B/$d.bmp --out $B/$d.png >/dev/null) &
done; wait
