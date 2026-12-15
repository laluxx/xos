"""Private, read-only reference observations and an explicit acceptance scorecard."""
import datetime
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import re
import shutil
import subprocess

from .config import ROOT
from .backend import state_dir

ENVIRONMENT=('WAYLAND_DISPLAY','DISPLAY','XDG_SESSION_TYPE','XDG_CURRENT_DESKTOP',
             'XDG_SESSION_DESKTOP','XDG_CONFIG_HOME','XDG_DATA_HOME','XDG_STATE_HOME',
             'QT_QPA_PLATFORMTHEME','QT_STYLE_OVERRIDE','XCURSOR_THEME','XCURSOR_SIZE',
             'HYPRCURSOR_THEME','HYPRCURSOR_SIZE','LANG','LC_CTYPE')
CATEGORIES=('Hyprland keybindings','Hyprland behavior','Plugin compatibility','Workspace behavior',
            'Compositor appearance','Emacs initialization','Emacs packages','Emacs commands',
            'Emacs keybindings','Emacs appearance','Emacs workflows','Desktop shell','Terminal',
            'Fish','Fonts','Themes','Applications','Hardware controls','Live session',
            'Installed session','Persistence','Upgrades','Rollback')
ROOTS=('hypr','quickshell','caelestia','emacs','kitty','fish','gtk-3.0','gtk-4.0','qt5ct','qt6ct',
       'fontconfig','fuzzel','btop','cava','yazi','mpv','systemd/user','starship.toml','mimeapps.list')


def workshop():
    path=ROOT/'context/impasto/fidelity.py'
    if not path.is_file(): raise ValueError('Reference inspection requires the complete XOS workshop checkout')
    spec=importlib.util.spec_from_file_location('xos_impasto_reference',path)
    module=importlib.util.module_from_spec(spec);spec.loader.exec_module(module)
    return module


def environment_snapshot(env):
    return {key:env[key] for key in ENVIRONMENT if key in env}


def active_environment():
    """Use a unique owned shell session; never reuse an old terminal signature."""
    candidates={}
    allowed=set(ENVIRONMENT)|{'HYPRLAND_INSTANCE_SIGNATURE','XDG_RUNTIME_DIR'}
    for process in Path('/proc').iterdir():
        if not process.name.isdecimal(): continue
        try:
            if process.stat().st_uid != os.getuid() or (process/'comm').read_text().strip() not in ('qs','quickshell'):
                continue
            data={}
            for entry in (process/'environ').read_bytes().split(b'\0'):
                key,sep,value=entry.partition(b'=')
                if sep and key.decode(errors='replace') in allowed:
                    data[key.decode()]=value.decode(errors='replace')
            signature=data.get('HYPRLAND_INSTANCE_SIGNATURE')
            if signature and data.get('XDG_RUNTIME_DIR') == f'/run/user/{os.getuid()}':
                candidates[signature]=data
        except OSError: continue
    if len(candidates) != 1:
        raise ValueError('A unique running desktop shell session could not be identified')
    return dict(os.environ,**next(iter(candidates.values())))


def root_observation(path):
    exists=path.exists()
    return {'path':str(path),'resolved':str(path.resolve()) if exists else None,
            'symlink':path.is_symlink(),'exists':exists}


def observe(args,limit=16384,environment=None):
    try:
        result=subprocess.run(args,capture_output=True,text=True,timeout=12,env=environment)
        if result.returncode or len(result.stdout)>limit: return {'available':False,'exit_code':result.returncode}
        return {'available':True,'output':result.stdout.strip()}
    except (OSError,subprocess.SubprocessError): return {'available':False}


def executable(name):
    found=shutil.which(name)
    if not found: return {'name':name,'available':False}
    path=Path(found).resolve()
    with path.open('rb') as stream: digest=hashlib.file_digest(stream,'sha256').hexdigest()
    version=observe([name,'--version'],4096)
    return {'name':name,'available':True,'path':found,'resolved':str(path),'sha256':digest,
            'version':version.get('output') if version['available'] else None,
            'package_owner':observe(['pacman','-Qo',str(path)],2048)}


def running_processes():
    """No argv or arbitrary process environment is exported."""
    names={'Hyprland','qs','quickshell','emacs','kitty','fish','awww-daemon'}
    rows=[]
    for process in Path('/proc').iterdir():
        if not process.name.isdecimal(): continue
        try:
            name=(process/'comm').read_text().strip()
            if name not in names or process.stat().st_uid != os.getuid(): continue
            binary=os.readlink(process/'exe')
            libraries=set()
            for line in (process/'maps').read_text().splitlines():
                fields=line.split(maxsplit=5)
                if len(fields)==6 and fields[5].startswith('/') and re.search(r'\.so(?:\.|$)',fields[5]):
                    libraries.add(fields[5])
            rows.append({'pid':int(process.name),'name':name,'executable':binary,'libraries':sorted(libraries)})
        except (OSError,ValueError): continue
    return rows


def editor_build():
    expression='''(progn (require 'json) (json-serialize
      (list :version emacs-version :repository (or emacs-repository-version "unknown")
            :configuration system-configuration-options
            :pgtk (if (featurep 'pgtk) t :false)
            :native_compilation (if (and (fboundp 'native-comp-available-p) (native-comp-available-p)) t :false)
            :tree_sitter (if (and (fboundp 'treesit-available-p) (treesit-available-p)) t :false)
            :modules (if (bound-and-true-p module-file-suffix) t :false)
            :sqlite (if (and (fboundp 'sqlite-available-p) (sqlite-available-p)) t :false)
            :json (if (fboundp 'json-serialize) t :false))))'''
    result=observe(['emacsclient','--alternate-editor=/bin/false','--eval',expression])
    if not result['available']: return result
    try: return {'available':True,**json.loads(json.loads(result['output']))}
    except (ValueError,TypeError):return {'available':False,'reason':'invalid editor build probe'}


def scorecard(reference):
    return {'schema':1,'kind':'xos-fidelity-scorecard','reference_id':reference['id'],
            'complete':False,'coverage':'No candidate observations have been compared yet; no percentage is reported.',
            'categories':[{'category':name,'status':'unverified','reference_observations':[],
                           'candidate_observations':[],'matches':[],'missing':[],
                           'differences':[],'unverified':['Functional and visual acceptance pending'],
                           'evidence':[]} for name in CATEGORIES]}


def capture(probe_frame=False):
    env=active_environment()
    home=Path.home(); config=Path(env.get('XDG_CONFIG_HOME',home/'.config'))
    module=workshop()
    session=module.capture(config,environment=env)
    if probe_frame:
        session['emacs']=module.emacs(environment=env,probe_frame=True)
    roots={name:root_observation(config/name) for name in ROOTS}
    extra={name:root_observation(home/name) for name in ('.emacs.d','.icons','.local/share/icons',
           '.local/share/fonts','.local/share/wallpapers','.local/share/applications','.local/bin','.local/lib/hypr')}
    tools=[executable(name) for name in ('Hyprland','quickshell','emacs','kitty','fish','awww','fennel','firefox')]
    processes=running_processes()
    units=['display-manager.service','NetworkManager.service','bluetooth.service','cups.socket',
           'avahi-daemon.service','power-profiles-daemon.service','upower.service','fwupd.service']
    services={name:observe(['systemctl','show','--no-pager','--property=Id,LoadState,ActiveState,FragmentPath',name]) for name in units}
    user_services={name:observe(['systemctl','--user','show','--no-pager','--property=Id,LoadState,ActiveState,FragmentPath',name])
                   for name in ('emacs.service','hyprpolkitagent.service','pipewire.service','pipewire-pulse.service','wireplumber.service')}
    snapshot=json.loads((ROOT/'personal.json').read_text())
    components=[]
    for name,row in roots.items():
        source=session['sources'].get(name,{}).get('files',{})
        components.append({'component':name,'original_source':row,'source_identity':source,
            'active_deployment':'unknown' if name not in ('hypr','quickshell','emacs') else 'See running session observations',
            'dependencies':[],'required_executables':[],'runtime_libraries':[],
            'services':[],'generated_artifacts':[],'hardware_dependencies':[],
            'current_xos':str(ROOT/'personal/home/.config'/name),
            'known_discrepancies':[],'verification_status':'source observed; behavior unverified'})
    data={'schema':1,'kind':'xos-reference-inventory','session':session,'components':components,
          'environment':environment_snapshot(env),'additional_roots':extra,
          'executables':tools,'processes':processes,'editor_build':editor_build(),
          'hyprland_version':observe(['hyprctl','-j','version'],environment=env),
          'loaded_plugins':observe(['hyprctl','plugin','list'],environment=env),
          'quickshell_instances':observe(['quickshell','list'],environment=env),
          'wallpaper':observe(['awww','query'],environment=env),
          'services':{'system':services,'user':user_services},
          'personal_snapshot_sha256':hashlib.sha256((ROOT/'personal.json').read_bytes()).hexdigest(),
          'upstream':snapshot['upstream'],
          'privacy':'Allowlisted environment, source fingerprints and application metadata only; no activity, buffer contents, credentials or arbitrary argv.'}
    # Omit process-local plugin handles from exported evidence.
    if data['loaded_plugins']['available']:
        data['loaded_plugins']['output']=re.sub(r'(?m)^\s*Handle:.*\n?', '',data['loaded_plugins']['output'])
    identity=hashlib.sha256(json.dumps(data,sort_keys=True).encode()).hexdigest()
    data['id']=identity
    stamp=datetime.datetime.now(datetime.timezone.utc).strftime('%Y%m%dT%H%M%SZ')
    directory=state_dir()/'reference'/(stamp+'-'+identity[:12]);directory.mkdir(parents=True,mode=0o700)
    def write(name,content):
        path=directory/name
        with path.open('x') as stream: os.chmod(path,0o600);stream.write(content)
    write('inventory.json',json.dumps(data,indent=2)+'\n')
    write('session.json',json.dumps(session,indent=2)+'\n')
    write('scorecard.json',json.dumps(scorecard(data),indent=2)+'\n')
    rows=['#+TITLE: XOS / observed Impasto reference', '', '* Evidence boundary',
          'Read-only capture of the running session. This is a reference inventory, not candidate certification.',
          '',f'Reference ID: ={identity}=',f'Git revision: ={observe(["git","rev-parse","HEAD"])["output"]}=',
          '', '* Components', '| Component | Source exists | Symlink | Behavior |', '|-']
    rows += [f'| {name} | {row["exists"]} | {row["symlink"]} | unverified |' for name,row in roots.items()]
    rows += ['', '* Known limitations','Required executables and dependency mappings are incomplete until source and behavioral analysis finishes.',
             'Opaque compositor callback IDs are not action equivalence. Hardware and installed-session acceptance remain pending.',
             'Private JSON and Org files remain outside source; review before sharing.']
    write('inventory.org','\n'.join(rows)+'\n')
    return {'reference_id':identity,'directory':str(directory),
            'hyprland_available':session.get('hyprland',{}).get('available',False),
            'emacs_available':session.get('emacs',{}).get('available',False),
            'certified':False}


def report(as_json=False,probe_frame=False):
    data=capture(probe_frame)
    if as_json: print(json.dumps(data,indent=2))
    else: print('XOS / REFERENCE INVENTORY / '+data['directory']+'\nBehavioral and installed fidelity remain unverified.')
    return 0 if data['hyprland_available'] and data['emacs_available'] else 1
