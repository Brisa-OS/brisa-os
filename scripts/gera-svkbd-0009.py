import sys
p=sys.argv[1]+'/svkbd.c'; s=open(p).read()
# 1) deslizar: não troca/solta a tecla apertada quando o dedo deriva
a='''	for (i = 0; i < numkeys; i++) {
		if (!IsModifierKey(keys[i].keysym) && keys[i].pressed == True &&
		    lostfocus != gainedfocus) {'''
b='''	/* Estação A13: o touch impreciso na faixa de baixo deriva 10-36 px entre apertar e soltar (medido
	   28/11): trocar de tecla ao deslizar fazia o toque mudar de tecla ou se perder. A tecla apertada
	   fica presa até soltar. */
	if (ispressing)
		return;
	for (i = 0; i < numkeys; i++) {
		if (!IsModifierKey(keys[i].keysym) && keys[i].pressed == True &&
		    lostfocus != gainedfocus) {'''
assert a in s, 'motion'; s=s.replace(a,b,1)
# 2) soltar: digita a tecla que foi apertada, não a da posição final
a='''	if (ev->x < 0 || ev->y < 0) {
		unpress(NULL, mod);
	} else if ((k = findkey(ev->x, ev->y))) {'''
b='''	/* Estação A13: solta a tecla que foi APERTADA (o dedo pode ter derivado para a vizinha) */
	k = NULL;
	for (i = 0; i < numkeys; i++)
		if (keys[i].pressed && !IsModifierKey(keys[i].keysym)) { k = &keys[i]; break; }
	if (k) {
		if (k->modifier == mod)
			unpress(k, 0);
		else if (k->modifier)
			unpress(k, k->modifier);
		else
			unpress(k, mod);
	} else if (ev->x < 0 || ev->y < 0) {
		unpress(NULL, mod);
	} else if ((k = findkey(ev->x, ev->y))) {'''
assert a in s, 'release'; s=s.replace(a,b,1)
# 3) sem repetição de teclas
a='''				} else if ((overlayidx == -1) && (duration >= repeat_delay)) {'''
b='''				} else if ((overlayidx == -1) && (duration >= repeat_delay) &&   /* Estação A13: só ⌫, Del e setas repetem (28/11) */
				    (ispressingkeysym == XK_BackSpace || ispressingkeysym == XK_Delete || ispressingkeysym == XK_Left ||
				     ispressingkeysym == XK_Right || ispressingkeysym == XK_Up || ispressingkeysym == XK_Down)) {'''
assert a in s, 'repeat'; s=s.replace(a,b,1)
open(p,'w').write(s); print('ok')
