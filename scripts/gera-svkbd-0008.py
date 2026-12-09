import sys
d=sys.argv[1]
p=d+'/svkbd.c'; s=open(p).read()
a='''	if (keysym == XF86XK_Copy || keysym == XF86XK_Paste) {
		XTestFakeKeyEvent(dpy, XKeysymToKeycode(dpy, keysym == XF86XK_Copy ? XK_Control_L : XK_Shift_L), True, 0);'''
b='''	/* Estação A13: ^C e ^D diretos (tela Term): o Ctrl "preso" se perde ao trocar de tela */
	if (keysym == XF86XK_Stop || keysym == XF86XK_Close) {
		XTestFakeKeyEvent(dpy, XKeysymToKeycode(dpy, XK_Control_L), True, 0);
		XTestFakeKeyEvent(dpy, XKeysymToKeycode(dpy, keysym == XF86XK_Stop ? XK_c : XK_d), True, 0);
		return;
	}
	if (keysym == XF86XK_Copy || keysym == XF86XK_Paste) {
		XTestFakeKeyEvent(dpy, XKeysymToKeycode(dpy, keysym == XF86XK_Copy ? XK_Control_L : XK_Shift_L), True, 0);'''
assert a in s, 'press'; s=s.replace(a,b,1)
a='''	if (keysym == XF86XK_Copy || keysym == XF86XK_Paste) {   /* Estação A13 */'''
b='''	if (keysym == XF86XK_Stop || keysym == XF86XK_Close) {   /* Estação A13 */
		XTestFakeKeyEvent(dpy, XKeysymToKeycode(dpy, keysym == XF86XK_Stop ? XK_c : XK_d), False, 0);
		XTestFakeKeyEvent(dpy, XKeysymToKeycode(dpy, XK_Control_L), False, 0);
		return;
	}
	if (keysym == XF86XK_Copy || keysym == XF86XK_Paste) {   /* Estação A13 */'''
assert a in s, 'release'; s=s.replace(a,b,1)
open(p,'w').write(s)
p=d+'/layout.mobile-intl.h'; s=open(p).read()
# tela principal: Tab
a='''	{ "?123", 0, XK_Cancel, 1.5 },
	{ "@", 0, XK_at, 1 },
	{ ":", 0, XK_colon, 1 },
	{ "", 0, XK_space, 4 },
	{ "✕", 0, XK_Break, 1 }, /* fecha o teclado */
	{ "↲ Enter", 0, XK_Return, 2.5 },'''
b='''	{ "?123", 0, XK_Cancel, 1.3 },
	{ "Tab", 0, XK_Tab, 1.2 },
	{ "@", 0, XK_at, 1 },
	{ ":", 0, XK_colon, 1 },
	{ "", 0, XK_space, 3.2 },
	{ "✕", 0, XK_Break, 1 }, /* fecha o teclado */
	{ "↲ Enter", 0, XK_Return, 2.3 },'''
assert a in s, 'en'; s=s.replace(a,b,1)
# ?123: a troca de tela vai para o Term
a='''	{ "abc", 0, XK_Cancel, 1.3 },'''
assert a in s, 'sym'; s=s.replace(a,'''	{ "Term", 0, XK_Cancel, 1.3 },''',1)
# Term no lugar do layout "navigation"
i=s.index('static Key keys_navigation[KEYS] = {'); j=s.index('\n};\n', i)+4
K=lambda l,k,w=1: '\t{ "%s", 0, %s, %s },' % (l,k,w)
rows=[[K('Esc','XK_Escape'),K('Tab','XK_Tab'),K('Ctrl','XK_Control_L'),K('Alt','XK_Alt_L'),K('|','XK_bar'),K('~','XK_asciitilde'),K('/','XK_slash'),K('-','XK_minus'),K('↑','XK_Up'),K('Del','XK_Delete'),K('⌫','XK_BackSpace',1.5)],
      [K('^C','XF86XK_Stop',1.2),K('^D','XF86XK_Close',1.2),K('Home','XK_Home'),K('End','XK_End'),K('PgUp','XK_Prior'),K('PgDn','XK_Next'),K('←','XK_Left'),K('↓','XK_Down'),K('→','XK_Right')],
      [K('abc','XK_Cancel',1.5),K('Copiar','XF86XK_Copy',1.5),K('Colar','XF86XK_Paste',1.5),K('','XK_space',3),K('✕','XK_Break'),K('↲','XK_Return',1.5)]]
novo='static Key keys_navigation[KEYS] = {   /* Estação A13: tela "Term" (terminal) */\n'+'\n\t{ 0 }, /* New row */\n'.join('\n'.join(r) for r in rows)+'\n};\n'
s=s[:i]+novo+s[j:]
open(p,'w').write(s)
print('ok')
