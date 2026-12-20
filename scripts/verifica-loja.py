import json,hashlib,os,sys
j=json.load(open('loja/loja.json')); ruins=[]
for a in j['apps']:
    p='loja/pacotes/'+a['arquivo']
    if not os.path.exists(p) or hashlib.sha256(open(p,'rb').read()).hexdigest()!=a['sha256']: ruins.append(p)
print(len(ruins),'ruins de',len(j['apps']))
if sys.argv[1:]==['apaga']:
    for p in ruins:
        try: os.remove(p)
        except OSError as e: print('não apagou',p,e)
