import sys
d=sys.argv[1]
p=d+'/svkbd.c'; s=open(p).read()
s=s.replace('#include <X11/extensions/XTest.h>\n','#include <X11/extensions/XTest.h>\n#include <X11/XKBlib.h>\n',1)
a='''void
drawkeyboard(void)
{'''
b='''/* Estação A13: Shift visível. Com um Shift preso, as letras aparecem maiúsculas e as teclas com
   2º rótulo mostram o símbolo que vão digitar (antes nada mudava e parecia que o Shift não funcionava). */
static int
shift_ativo(void)
{
	int i;
	for (i = 0; i < numkeys; i++)
		if (keys[i].pressed && (keys[i].keysym == XK_Shift_L || keys[i].keysym == XK_Shift_R || keys[i].keysym == XK_Shift_Lock))
			return 1;
	return 0;
}
/* Estação A13: tecla de símbolo que, no mapa do X, fica no nível do Shift (@ ! : ? ...): o teclado
   aperta o Shift sozinho, para dar para ter @ e : direto, sem Shift. */
static int
precisa_shift(KeySym ks)
{
	KeyCode kc = XKeysymToKeycode(dpy, ks);
	if (!kc || (ks >= XK_a && ks <= XK_z))
		return 0;
	return XkbKeycodeToKeysym(dpy, kc, 0, 0) != ks && XkbKeycodeToKeysym(dpy, kc, 0, 1) == ks;
}

void
drawkeyboard(void)
{'''
assert a in s, 'drawkeyboard'; s=s.replace(a,b,1)
a='''	} else if (k->label) {
		l = k->label;
	} else {
		l = XKeysymToString(k->keysym);
	}'''
b='''	} else if (shift_ativo() && k->label2 && k->label2[0] && !IsModifierKey(k->keysym)) {
		l = k->label2;   /* Estação A13: mostra o que o Shift vai digitar */
	} else if (k->label) {
		l = k->label;
	} else if (shift_ativo() && k->keysym >= XK_a && k->keysym <= XK_z) {
		static char maiuscula[2];
		maiuscula[0] = 'A' + (k->keysym - XK_a); maiuscula[1] = 0;
		l = maiuscula;
	} else {
		l = XKeysymToString(k->keysym);
	}'''
assert a in s, 'rotulo'; s=s.replace(a,b,1)
a='''			for (i = 0; i < numkeys; i++) {
				if (keys[i].pressed && IsModifierKey(keys[i].keysym)) {
					simulate_keyrelease(keys[i].keysym);
				}
			}
		}
	}
	drawkey(k, True);
}'''
b='''			for (i = 0; i < numkeys; i++) {
				if (keys[i].pressed && IsModifierKey(keys[i].keysym)) {
					simulate_keyrelease(keys[i].keysym);
				}
			}
		}
	}
	if (k->keysym == XK_Shift_L || k->keysym == XK_Shift_R || k->keysym == XK_Shift_Lock)
		drawkeyboard();   /* Estação A13: letras maiúsculas / símbolos aparecem */
	else
		drawkey(k, True);
}'''
assert a in s, 'press'; s=s.replace(a,b,1)
a='''unpress(Key *k, KeySym buttonmod)
{
	int i;
	Bool neutralizebuttonmod = False;
'''
b='''unpress(Key *k, KeySym buttonmod)
{
	int i;
	Bool neutralizebuttonmod = False;
	int tinha_shift = shift_ativo();   /* Estação A13 */
'''
assert a in s, 'unpress'; s=s.replace(a,b,1)
i0=s.index('\nunpress(Key *k, KeySym buttonmod)\n{')
j=s.index('\n}\n', s.index('if (k == NULL || !IsModifierKey(k->keysym)) {', i0))
s=s[:j]+'\n\tif (tinha_shift && !shift_ativo())\n\t\tdrawkeyboard();   /* Estação A13: volta às minúsculas */'+s[j:]
a='''	code = XKeysymToKeycode(dpy, keysym);
	if (code == 0)
		code = tmp_remap(keysym);
	XTestFakeKeyEvent(dpy, code, True, 0);
}'''
b='''	code = XKeysymToKeycode(dpy, keysym);
	if (code == 0)
		code = tmp_remap(keysym);
	if (precisa_shift(keysym))   /* Estação A13: @ : ? etc. direto */
		XTestFakeKeyEvent(dpy, XKeysymToKeycode(dpy, XK_Shift_L), True, 0);
	XTestFakeKeyEvent(dpy, code, True, 0);
}'''
assert a in s, 'keypress'; s=s.replace(a,b,1)
i0=s.index('\nsimulate_keyrelease(KeySym keysym)\n{')
e=s.index('\n}\n', i0); blk=s[i0:e]
assert 'XTestFakeKeyEvent(dpy, code, False, 0);' in blk, 'keyrelease'
s=s[:i0]+blk.replace('XTestFakeKeyEvent(dpy, code, False, 0);','XTestFakeKeyEvent(dpy, code, False, 0);\n\tif (precisa_shift(keysym))\n\t\tXTestFakeKeyEvent(dpy, XKeysymToKeycode(dpy, XK_Shift_L), False, 0);')+s[e:]
open(p,'w').write(s)
p=d+'/layout.mobile-intl.h'; s=open(p).read()
def troca(nome, novo):
    global s
    i=s.index('static Key %s[KEYS] = {' % nome); j=s.index('\n};\n', i)+4
    s=s[:i]+novo+s[j:]
L=lambda rows: '\n\t{ 0 }, /* New row */\n'.join('\n'.join('\t'+k for k in r) for r in rows)
en=[[ '{ "1", "!", XK_1, 1 },','{ "2", "@", XK_2, 1 },','{ "3", "#", XK_3, 1 },','{ "4", "$", XK_4, 1 },','{ "5", "%", XK_5, 1 },','{ "6", "^", XK_6, 1 },','{ "7", "&", XK_7, 1 },','{ "8", "*", XK_8, 1 },','{ "9", "(", XK_9, 1 },','{ "0", ")", XK_0, 1 },','{ "⌫", 0, XK_BackSpace, 1.5 },'],
    ['{ 0, 0, XK_%s, 1 },'%c for c in 'qwertyuiop']+['{ "-", "_", XK_minus, 1 },'],
    ['{ 0, 0, XK_%s, 1 },'%c for c in 'asdfghjkl']+['{ "ç", "Ç", XK_ccedilla, 1 },','{ "\'", "\\"", XK_apostrophe, 1 },'],
    ['{ "⇧ Shift", 0, XK_Shift_L, 1.5 },']+['{ 0, 0, XK_%s, 1 },'%c for c in 'zxcvbnm']+['{ ",", "<", XK_comma, 1 },','{ ".", ">", XK_period, 1 },','{ "/", "?", XK_slash, 1 },'],
    ['{ "?123", 0, XK_Cancel, 1.5 },','{ "@", 0, XK_at, 1 },','{ ":", 0, XK_colon, 1 },','{ "", 0, XK_space, 4 },','{ "✕", 0, XK_Break, 1 }, /* fecha o teclado */','{ "↲ Enter", 0, XK_Return, 2.5 },']]
sy=[[ '{ "%s", 0, XK_%s, 1 },'%x for x in (('!','exclam'),('@','at'),('#','numbersign'),('$','dollar'),('%','percent'),('&','ampersand'),('*','asterisk'),('(','parenleft'),(')','parenright'))]+['{ "⌫", 0, XK_BackSpace, 1.5 },'],
    ['{ "%s", 0, XK_%s, 1 },'%x for x in (('-','minus'),('_','underscore'),('=','equal'),('+','plus'),('[','bracketleft'),(']','bracketright'),('{','braceleft'),('}','braceright'),('\\\\','backslash'),('|','bar'))],
    ['{ "%s", 0, XK_%s, 1 },'%x for x in ((';','semicolon'),(':','colon'),("'",'apostrophe'),('\\"','quotedbl'),(',','comma'),('.','period'),('/','slash'),('?','question'),('<','less'),('>','greater'))],
    ['{ "%s", 0, XK_%s, 1 },'%x for x in (('~','asciitilde'),('^','asciicircum'),('á','aacute'),('é','eacute'),('í','iacute'),('ó','oacute'),('ú','uacute'),('ã','atilde'),('õ','otilde'),('ç','ccedilla'))],
    ['{ "abc", 0, XK_Cancel, 1.5 },']+['{ "%s", 0, XK_%s, 1 },'%x for x in (('â','acircumflex'),('ê','ecircumflex'),('ô','ocircumflex'),('à','agrave'))]+['{ "", 0, XK_space, 2.5 },','{ "✕", 0, XK_Break, 1 }, /* fecha o teclado */','{ "↲", 0, XK_Return, 1.5 },']]
troca('keys_en','static Key keys_en[KEYS] = {   /* Estação A13: QWERTY com números, ç, @ : / direto; Shift visível */\n'+L(en)+'\n};\n')
troca('keys_symbols','static Key keys_symbols[KEYS] = {   /* Estação A13: símbolos e acentos, todos direto */\n'+L(sy)+'\n};\n')
open(p,'w').write(s)
print('ok')
