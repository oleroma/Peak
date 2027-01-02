#!/bin/sh
# turns.sh OUT : run back 180 at many moments of the stride. How long both boots are in the air within a second after the turn is ordered. Run it inside the repository.
[ -d Assets/Built/People/SoldierOlive ] || { echo 'run this inside the repository, with its models' >&2; exit 1; }
for d in 3 5 7; do for t in 3.00 3.05 3.10 3.15 3.20 3.25 3.30 3.35 3.40 3.45 3.50 3.55 3.60 3.65; do
	FEET=1 TURN=$t DELAY=$d "$1/strip" back /tmp/turns.rgb 5 .1 1 | awk -v d=$d -v T=$t '$1>T&&$1<T+1.3&&$8>8.2&&$11>8.2{n++; if(n==1){s=$1;m=0} x=($8<$11?$8:$11); if(x>m)m=x; if(n>b){b=n;bs=s;bm=m} next} {n=0} END{printf "delay %d, turn at %s: longest in the air %.2f s from %s, lower boot up to %.0f cm\n",d,T,b/60,bs,bm}'
done; done
