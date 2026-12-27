"""Install, start and check the Age of Empires port on an Xbox in Dev Mode. Usage: deploy.py <xbox-ip> [screenshot.png] [--data "<Age of Empires folder>"] [--script lines.txt] [--wait seconds]
--data uploads your own game files to the app's private storage; it is only needed once."""
import base64, http.cookiejar, json, os, re, ssl, struct, sys, time, urllib.error, urllib.parse, urllib.request
args = sys.argv[1:]; game = args.pop(args.index('--data') + 1) if '--data' in args else None; script = args.pop(args.index('--script') + 1) if '--script' in args else None; wait = int(args.pop(args.index('--wait') + 1)) if '--wait' in args else 25; args = [a for a in args if a not in ('--data', '--script', '--wait')]
ip = args[0]; shot = args[1] if len(args) > 1 else 'build/xbox.png'; base = f'https://{ip}:11443'
ctx = ssl.create_default_context(); ctx.check_hostname = False; ctx.verify_mode = ssl.CERT_NONE   # Dev Mode uses a self-signed certificate
jar = http.cookiejar.CookieJar(); op = urllib.request.build_opener(urllib.request.HTTPSHandler(context=ctx), urllib.request.HTTPCookieProcessor(jar))
def call(path, data=None, headers=None, method=None):
    tok = next((c.value for c in jar if c.name == 'CSRF-Token'), '')
    q = urllib.request.Request(base + path, data=data, headers={'X-CSRF-Token': tok, **(headers or {})}, method=method)
    try:
        with op.open(q, timeout=300 if data and len(data) > 1 << 25 else 20) as r: return r.status, r.read()
    except urllib.error.HTTPError as e: return e.code, e.read()
b64 = lambda s: urllib.parse.quote(base64.b64encode(s.encode()).decode(), safe='')
def pkg():
    return next((p for p in json.loads(call('/api/app/packagemanager/packages')[1])['InstalledPackages'] if p['PackageFullName'].startswith('HomeDev.AoeXbox_')), None)
call('/')
old = pkg()
if old: call('/api/taskmanager/app?package=' + b64(old['PackageFullName']), method='DELETE')
b = 'aoeboundary'; body = open('build/Aoe.msix', 'rb').read()
want = re.search(r'<Identity[^>]* Version="([^"]+)"', open('package/AppxManifest.xml', encoding='utf8').read())[1]
if old and f'_{want}_' in old['PackageFullName'] and "--reinstall" not in sys.argv: print('already installed')
else:
    body = (f'--{b}\r\nContent-Disposition: form-data; name="Aoe.msix"; filename="Aoe.msix"\r\nContent-Type: application/octet-stream\r\n\r\n').encode() + body + f'\r\n--{b}--\r\n'.encode()
    print('install', *call('/api/app/packagemanager/package?package=Aoe.msix', body, {'Content-Type': f'multipart/form-data; boundary={b}'}))
    for _ in range(20):
        time.sleep(1); s, r = call('/api/app/packagemanager/state')
        if s != 204: break
    print('state', s, r.decode(errors='replace').strip())
for _ in range(15):   # the list can show the old version for a few seconds after an install
    p = pkg()
    if p and f'_{want}_' in p['PackageFullName']: break
    time.sleep(1)
full = p['PackageFullName']; print(full)
launch = lambda: call(f"/api/taskmanager/app?appid={b64(p['PackageRelativeId'])}&package={b64(full)}", b'')
if game:   # the storage folder only exists after a first start, so start the app once; without game files it closes by itself
    launch(); time.sleep(5); call('/api/taskmanager/app?package=' + b64(full), method='DELETE'); time.sleep(1)
    # pack the needed files into one aoe.pak and send it; the app unpacks it when it starts. Movies and saves are left out.
    pak = bytearray(b'APAK'); count = 0
    def add(rel, f):
        global pak, count
        r = rel.replace('\\', '/').encode(); blob = open(f, 'rb').read(); pak += struct.pack('<IQ', len(r), len(blob)) + r + blob; count += 1
    for top in ('data', 'data2', 'ai', 'campaign', 'scenario', 'sound'):
        for d, sub, names in os.walk(os.path.join(game, top)):
            for n in names: add(os.path.relpath(os.path.join(d, n), game), os.path.join(d, n))
    for n in ('language.dll', 'languagex.dll', 'game0.nfo', 'mapdefault.bmp'):   # the DLLs are only read for their text
        if os.path.exists(os.path.join(game, n)): add(n, os.path.join(game, n))
    fonts = os.path.join(os.environ['WINDIR'], 'Fonts')   # this PC's own fonts, so the text looks right
    for n, f in (('arial', 'arial.ttf'), ('arialbold', 'arialbd.ttf'), ('copperplategothiclight', 'COPRGTL.TTF'), ('comicsansms', 'comic.ttf'), ('comicsansmsbold', 'comicbd.ttf')):
        if os.path.exists(os.path.join(fonts, f)): add(f'fonts/{n}.ttf', os.path.join(fonts, f))
    pak += struct.pack('<I', 0); print(f'sending {count} files, {len(pak) >> 20} MB')
    body = f'--{b}\r\nContent-Disposition: form-data; name="aoe.pak"; filename="aoe.pak"\r\nContent-Type: application/octet-stream\r\n\r\n'.encode() + pak + f'\r\n--{b}--\r\n'.encode(); del pak
    print('upload', *call(f'/api/filesystem/apps/file?knownfolderid=LocalAppData&packagefullname={full}&path=%5C%5CLocalState', body, {'Content-Type': f'multipart/form-data; boundary={b}'}))
def put(name, data):
    x = f'--{b}\r\nContent-Disposition: form-data; name="{name}"; filename="{name}"\r\nContent-Type: application/octet-stream\r\n\r\n'.encode() + data + f'\r\n--{b}--\r\n'.encode()
    return call(f'/api/filesystem/apps/file?knownfolderid=LocalAppData&packagefullname={full}&path=%5C%5CLocalState', x, {'Content-Type': f'multipart/form-data; boundary={b}'})
if script: print('script', put('test.txt', open(script, 'rb').read())[0])
print('launch', *call(f"/api/taskmanager/app?appid={b64(p['PackageRelativeId'])}&package={b64(full)}", b''))
time.sleep(wait)
s, img = call('/ext/screenshot?download=true'); open(shot, 'wb').write(img); print('screenshot', s, len(img))
call('/api/taskmanager/app?package=' + b64(full), method='DELETE') if script else None; time.sleep(1 if script else 0)   # the log can only be read once the game has closed
s, log = call(f'/api/filesystem/apps/file?knownfolderid=LocalAppData&filename=startup.log&packagefullname={full}&path=%5C%5CLocalState'); print('log', s); print(log.decode(errors='replace'))
print('running', [(x['ImageName'], x.get('CPUUsage'), x.get('PrivateWorkingSet')) for x in json.loads(call('/api/resourcemanager/processes')[1])['Processes'] if 'Aoe' in x.get('ImageName', '')])
