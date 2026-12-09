import sys
p=sys.argv[1]+'/svkbd.c'; s=open(p).read()
# 1) apertar tecla normal sempre marca como apertada (antes invertia: 2 eventos de aperto do touch a "soltavam")
a='''	k->pressed = !k->pressed;

	printdbg("Begin click: %ld\\n", k->keysym);'''
b='''	/* Estação A13: modificador (Shift/Ctrl) alterna; tecla normal sempre fica apertada. O touch às vezes
	   manda 2 apertos seguidos: a inversão "soltava" a tecla, o X recebia o aperto sem o soltar e
	   autorrepetia ("iiii...", 28/11). */
	if (IsModifierKey(k->keysym))
		k->pressed = !k->pressed;
	else
		k->pressed = 1;

	printdbg("Begin click: %ld\\n", k->keysym);'''
assert a in s, 'press'; s=s.replace(a,b,1)
# 2) aperto adiado (pressonrelease) sempre recebe o soltar
a='''		simulate_keypress(k->keysym);
		pressbegin.tv_sec = 0;
		pressbegin.tv_usec = 0;
	}'''
b='''		simulate_keypress(k->keysym);
		k->pressed = 1;   /* Estação A13: garante o "soltar" logo abaixo (senão o X autorrepetia) */
		pressbegin.tv_sec = 0;
		pressbegin.tv_usec = 0;
	}'''
assert a in s, 'delayed'; s=s.replace(a,b,1)
open(p,'w').write(s); print('ok')
