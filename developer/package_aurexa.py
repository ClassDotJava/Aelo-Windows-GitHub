"""Stage the native manifest, compile NSIS, and export matching source for sharing."""
from pathlib import Path
import hashlib,json,os,re,shutil,subprocess,tempfile,time,zipfile
import xml.etree.ElementTree as ET

def find_nsis(environment):
    candidates=[]
    found=shutil.which('makensis',path=environment.get('PATH',''))
    if found:candidates.append(Path(found))
    for key in ('ProgramFiles(x86)','ProgramFiles','LOCALAPPDATA'):
        if environment.get(key):
            base=Path(environment[key]);candidates.extend([base/'NSIS/makensis.exe',base/'Programs/NSIS/makensis.exe'])
    for p in candidates:
        if p.is_file():return p
    raise RuntimeError('NSIS 3 is missing. Install NSIS from https://nsis.sourceforge.io/Download and run python developer/build_aurexa.py --installer again.')

def cache_options(cache):
    options={}
    for line in cache.read_text(encoding='utf-8',errors='replace').splitlines():
        if not line or line.startswith(('#','//')) or '=' not in line or ':' not in line.split('=',1)[0]:continue
        name,value=line.split('=',1);options[name.split(':',1)[0]]=value
    return options

def manifest_command(python,source,stage,options):
    build=source/'build-vc170-64/newview';newview=source/'indra/newview'
    return [python,newview/'viewer_manifest.py','--platform=windows','--arch=x86_64',
            '--actions=copy package','--configuration=Release','--buildtype=Release',
            '--channel=Aelo Viewer','--grid=agni','--velopack=OFF',
            '--source='+str(newview),'--artwork='+str(newview),'--build='+str(build),
            '--dest='+str(stage),'--versionfile='+str(build/'viewer_version.txt'),
            '--bugsplat='+options.get('BUGSPLAT_DB',''),
            '--discord='+options.get('USE_DISCORD','OFF'),
            '--openal='+options.get('USE_OPENAL','OFF'),
            '--tracy='+options.get('USE_TRACY','OFF')]

def source_files(source,kit):
    # Include only repository-tracked source plus the update's declared overlay.
    # Never sweep arbitrary untracked files, caches, logs or local credentials.
    def listed(*flags):
        found=subprocess.check_output(['git','ls-files','-z',*flags],cwd=source).decode('utf-8').split('\0')
        return {n for n in found if n}
    payload=json.loads((kit/'source-lock.json').read_text(encoding='utf-8'))['prepared_083_themes_sha256']
    # Upstream files this update removes (a window Aelo replaced, say) are gone from the
    # checkout the viewer was built from, so its source leaves them out as well.
    # Everything the update itself ships must still be there.
    retired=listed('--deleted')-set(payload)
    if retired:print('Source export leaves out '+str(len(retired))+' upstream files this update removes.',flush=True)
    names=(listed()-retired)|set(payload)
    for name in sorted(names):
        path=source/name
        if path.is_symlink():raise RuntimeError('Source export refuses symlinks: '+name)
        if not path.is_file():raise RuntimeError('Source export is missing: '+name)
        yield path,'viewer/'+name

def export_source(source, kit, destination):
    """Export the matching viewer source and its reproducible build kit."""
    kit = Path(kit)
    required = ('developer/build_aurexa.py', 'developer/package_aurexa.py', 'source-lock.json')
    optional = (
        'developer/aelo_theme_update.py', 'developer/build_macos.py', 'developer/package_macos.py',
        'developer/PREPARE_WINDOWS_REPOSITORY.py', 'developer/PREPARE_MAC_REPOSITORY.py',
        'README.md', 'CHANGELOG.md',
        'CONTRIBUTING.md', 'LICENSE', '.gitattributes', '.gitignore',
        'docs/BUILDING.md', 'docs/RELEASING.md', 'docs/assets/aelo-mark.webp', 'developer/README.md',
        '.github/workflows/build-windows.yml', '.github/workflows/build-macos.yml',
    )
    with zipfile.ZipFile(destination, 'w', zipfile.ZIP_DEFLATED, compresslevel=6) as archive:
        for path, name in source_files(source, kit):
            archive.write(path, name)
        for name in required:
            archive.write(kit / name, 'build-kit/' + name)
        for name in optional:
            path = kit / name
            if path.is_file():
                archive.write(path, 'build-kit/' + name)
        payload = json.loads((kit / 'source-lock.json').read_text(encoding='utf-8'))['prepared_083_themes_sha256']
        for name in sorted(payload):
            path = kit / 'source' / name
            if path.is_symlink():
                raise RuntimeError('Source export refuses symlinks: ' + str(path))
            archive.write(path, 'build-kit/source/' + name)
        for folder in ('tests', 'tools', 'blender_addon'):
            for path in sorted((kit / folder).rglob('*')):
                relative = path.relative_to(kit)
                if any(part in {'.git', '__pycache__', 'node_modules'} for part in relative.parts):
                    continue
                if not path.is_file() or path.name == '.env' or path.suffix in {'.pyc', '.log', '.exe', '.obj', '.pdb', '.p12', '.pfx'}:
                    continue
                if path.is_symlink():
                    raise RuntimeError('Source export refuses symlinks: ' + str(path))
                archive.write(path, 'build-kit/' + relative.as_posix())
        archive.writestr('README.txt',
            'Aelo Viewer matching source\n\n'
            'viewer/ contains the complete source for this binary.\n'
            'build-kit/ contains the locked source update and build tools.\n'
            'See build-kit/README.md and build-kit/docs/BUILDING.md.\n')

def file_sha256(path):
    digest=hashlib.sha256()
    with path.open('rb') as stream:
        for chunk in iter(lambda:stream.read(1024*1024),b''):digest.update(chunk)
    return digest.hexdigest()

def validate_skin_payload(stage, source=None):
    textures=stage/'skins/default/textures'
    try:
        tree=ET.parse(textures/'textures.xml')
    except (OSError,ET.ParseError) as exc:
        raise RuntimeError('Installer texture map is missing or invalid.') from exc
    names={'aurexa/login/AurexaLogo.png','aurexa/login/Glow.png','aurexa/dock/aurexa_ao.png'}
    names.update(node.get('file_name') for node in tree.getroot()
                 if node.get('file_name','').startswith('aurexa/'))
    # Full-size art that downloads on first use isn't in the public source, so a
    # viewer built from it has none. Every other picture still has to be here.
    listing=stage/'app_settings/aurexa_shop_art_downloads.json'
    if listing.is_file():names-=set(json.loads(listing.read_text(encoding='utf-8'))['files'])
    missing=sorted(name for name in names if not (textures/name).is_file())
    if missing:
        raise RuntimeError('Installer is missing Aelo UI textures: '+', '.join(missing[:8]))
    if source is not None:
        # Check against source, not just the staged map: an outdated map can
        # otherwise hide missing artwork, fonts or the beginner-guide layout.
        newview=source/'indra/newview'
        appearance_manifest=newview/'app_settings/aurexa_appearance_assets.json'
        retired=set()
        if appearance_manifest.is_file():
            retired=set(json.loads(appearance_manifest.read_text(encoding='utf-8'))['retired_texture_paths'])
            included=sorted(name for name in retired if (stage/name).is_file())
            if included:
                raise RuntimeError('Installer contains retired artwork: '+included[0])
        expected={}
        for path in (newview/'skins').rglob('*'):
            if path.is_file() and (path.suffix=='.xml' or 'textures' in path.relative_to(newview/'skins').parts):
                name=path.relative_to(newview).as_posix()
                if name not in retired:expected[name]=path
        for path in list((newview/'app_settings').glob('toolbars-aurexa-*.xml')) + list((newview/'app_settings').glob('aurexa*.lsl')) + list((newview/'app_settings').glob('aurexa*.json')):
            expected[path.relative_to(newview).as_posix()]=path
        for folder in (source/'indra/packages/fonts',newview/'fonts'):
            for pattern in ('*.ttf','*.txt'):
                for path in folder.glob(pattern):expected['fonts/'+path.name]=path
        required=('skins/default/xui/en/floater_aurexa_help.xml',
                  'skins/default/xui/en/panel_login.xml',
                  'skins/default/textures/textures.xml',
                  'fonts/UnifrakturCook-Bold.ttf',
                  'app_settings/toolbars-aurexa-sims.xml',
                  'app_settings/toolbars-aurexa-macos.xml',
                  'app_settings/aurexa_unpacker.lsl',
                  'app_settings/aurexa_shared_food.lsl')
        for name in required:
            if name not in expected:raise RuntimeError('Source UI is incomplete: '+name)
        mismatched=[name for name,path in expected.items()
                    if not (stage/name).is_file() or file_sha256(stage/name)!=file_sha256(path)]
        if mismatched:
            raise RuntimeError('Installer UI differs from source (missing or damaged files): '+', '.join(sorted(mismatched)[:8]))
        print('Verified exact UI payload: '+str(len(expected))+' artwork, layout and font files.',flush=True)

def leave_out_downloaded_art(textures,source,nsis_script=None):
    """Full-size shop art downloads the first time it's shown (see
    tools/publish_shop_art.py), so the installers leave it out. The small
    previews stay: they show until the full picture arrives. Returns bytes saved."""
    newview=source/'indra/newview'
    listing=newview/'app_settings/aurexa_shop_art_downloads.json'
    if not listing.is_file():return 0
    listed=json.loads(listing.read_text(encoding='utf-8'))
    files=listed['files']
    art=newview/'skins/default/textures'
    # Every full-size picture in a whole folder downloads. Theme art shares its
    # folders with pictures that ship, so there only the listed ones are checked.
    folders=set(listed['whole_folders']) if 'whole_folders' in listed else {name.rsplit('/',1)[0] for name in files}
    unlisted=sorted(folder+'/'+path.name for folder in folders for path in (art/folder).glob('*')
                    if path.suffix in ('.png','.jpg') and not path.stem.endswith('-preview') and folder+'/'+path.name not in files)
    # The public source has no plain copies of newer pictures. One that isn't
    # here can't end up in an installer, and the viewer downloads it anyway.
    changed=sorted(name for name,entry in files.items()
                   if (art/name).is_file() and file_sha256(art/name)!=entry.get('art',entry['sha256']))
    if unlisted or changed:
        raise RuntimeError('Shop art changed since it was put online ('+(unlisted+changed)[0]+'). '
                           'Run: py -3.12 tools/publish_shop_art.py --upload, register the source, then build again.')
    saved=0
    for name in files:
        path=textures/name
        if path.is_file():saved+=path.stat().st_size;path.unlink()
    if nsis_script is not None:
        paths={('skins/default/textures/'+name).replace('/','\\') for name in files}
        packed={'File "'+path+'"' for path in paths}
        checked={'FileOpen $0 "$INSTDIR\\'+path+'" r' for path in paths}
        lines=nsis_script.read_text(encoding='utf-8',errors='surrogateescape').splitlines(keepends=True)
        kept=[];index=0;removed=0
        while index<len(lines):
            line=lines[index].strip()
            if line in packed:index+=1;removed+=1;continue
            if line in checked:
                # The setup's after-install size check for this file: ClearErrors,
                # FileOpen, IfErrors, FileSeek, IfErrors, FileClose, StrCmp.
                block=[l.strip() for l in lines[index:index+6]]
                if len(block)<6 or block[1]!='IfErrors install_failed' or not block[5].startswith('StrCmp $1 '):
                    raise RuntimeError('Unexpected installer check layout near '+line)
                if kept and kept[-1].strip()=='ClearErrors':kept.pop()
                index+=6;removed+=1;continue
            kept.append(lines[index]);index+=1
        if removed!=2*len(files):
            raise RuntimeError('Installer script lists '+str(removed)+' entries for '+str(len(files))+' downloaded pictures; expected two each.')
        # Setup copies over an older Aelo without clearing it, and the viewer uses a
        # picture it finds installed. One left from an older version would be cut up
        # with the new layout and never replaced, so setup deletes them all.
        places=[i for i,line in enumerate(kept) if line.strip().startswith('WriteUninstaller ')]
        if len(places)!=1:raise RuntimeError('Installer script has no single WriteUninstaller line to delete old pictures before.')
        kept[places[0]:places[0]]=['  Delete "$INSTDIR\\'+path+'"\n' for path in sorted(paths)]+['  IfErrors install_failed\n']
        nsis_script.write_text(''.join(kept),encoding='utf-8',errors='surrogateescape')
    return saved

def check_release_number(source,kit,exe):
    """The viewer must call itself what the source says. If the number was changed
    while the viewer was compiling, it still has the old one inside, and everyone
    who installs it is asked to update again and again. Returns the number."""
    def wanted(folder):
        text=(folder/'indra/newview/llaeloupdater.h').read_text(encoding='utf-8')
        found=re.search(r'^#define AELO_RELEASE_NUMBER "([0-9.]+)"',text,re.M)
        if not found:raise RuntimeError('The Aelo release number is missing from llaeloupdater.h.')
        return found.group(1)
    inside=sorted({n.decode() for n in re.findall(rb'This is Aelo release ([0-9.]+)\.\x00',exe.read_bytes())})
    expected=sorted({wanted(source),wanted(kit/'source')})
    if len(expected)!=1 or inside!=expected:
        raise RuntimeError('This viewer says it is Aelo '+(' and '.join(inside) or '(no number)')+
                           ', but the source says '+' and '.join(expected)+'. The number was probably changed while it was building. '
                           'No installer was made. Run the build again.')
    return expected[0]

# NSIS keeps a solid installer's files in one block, uncompressed, until it has
# them all, and no block can pass 2 GB: makensis then stops with "Internal
# compiler error #12345: error mmapping datablock". Leave room for the uninstaller.
SOLID_PAYLOAD_LIMIT=2000<<20

def fit_compressor(stage,script,limit=SOLID_PAYLOAD_LIMIT):
    """Solid LZMA makes the smallest setup, but only while the files total under
    2 GB. Past that, each file is compressed on its own. Returns the size of the
    files when the compressor was changed, else 0."""
    payload=sum(path.stat().st_size for path in stage.rglob('*') if path.is_file())
    if payload<=limit:return 0
    text=script.read_text(encoding='utf-8',errors='surrogateescape')
    eased=re.sub(r'(?im)^(\s*SetCompressor\b[^\r\n]*?)\s+/SOLID\b',r'\1',text,count=1)
    if eased==text:return 0
    script.write_text(eased,encoding='utf-8',errors='surrogateescape')
    return payload

def _clear_installer_stage(work, stage, created):
    """Remove only the directory made for this invocation. Never sweep work."""
    for attempt in range(3):
        try:
            if (stage.parent != work or not stage.name.startswith('aurexa-package-')
                    or stage.resolve(strict=True) != stage
                    or not os.path.samestat(created, stage.lstat())):
                print(f'Installer staging directory changed. Leaving {stage} in place.', flush=True)
                return
            shutil.rmtree(stage)
            return
        except OSError as error:
            # Windows can briefly lock new files during scanning. The verified
            # release is already complete, even if a temporary file stays busy.
            if attempt == 2:
                print(f'Could not fully clear installer staging at {stage}: {error}', flush=True)
                return
            time.sleep(0.25 * (attempt + 1))

def build_installer(kit,source,work,python,environment,run,nsis,quick=False):
    options=cache_options(source/'build-vc170-64/CMakeCache.txt')
    if options.get('VIEWER_CHANNEL')!='Aelo Viewer':raise RuntimeError('Refusing to package a non-Aelo build.')
    # Fresh directory means an older successful installer can never be mistaken
    # for the output of this attempt. Keep failed attempts for diagnosis.
    work=Path(work).resolve(strict=True)
    stage=Path(tempfile.mkdtemp(prefix='aurexa-package-',dir=work))
    created=stage.lstat()
    run(manifest_command(python,source,stage,options),source/'build-vc170-64/newview',environment)
    for name in ('AeloViewer.exe','aurexa.ico','aurexa_setup.nsi','app_settings/settings.xml',
                 'aelo-replay/ffmpeg.exe','aelo-replay/encoder.json','aelo-replay/GPL-3.0.txt','aelo-replay/THIRD_PARTY_NOTICES.txt',
                 'app_settings/aurexa_audio/soft-pop.wav','skins/default/textures/textures.xml','licenses.txt'):
        if not (stage/name).is_file():raise RuntimeError('Installer payload is missing '+name)
    number=check_release_number(source,kit,stage/'AeloViewer.exe')
    validate_skin_payload(stage,source)
    saved=leave_out_downloaded_art(stage/'skins/default/textures',source,stage/'aurexa_setup.nsi')
    if saved:print('Shop art downloads when first shown: '+format(saved/(1<<20),'.0f')+' MB left out of the installer.',flush=True)
    if quick:
        # Testing builds: zlib packs several times faster than solid LZMA; the
        # setup file is larger. Public releases keep the smallest download.
        script=stage/'aurexa_setup.nsi';text=script.read_text(encoding='utf-8',errors='surrogateescape')
        script.write_text(re.sub(r'(?im)^\s*SetCompressor\b[^\r\n]*','SetCompressor zlib',text,count=1),encoding='utf-8',errors='surrogateescape')
        print('Quick installer: lighter compression for testing.',flush=True)
    else:
        payload=fit_compressor(stage,stage/'aurexa_setup.nsi')
        if payload:print('Installer files total '+format(payload/(1<<20),'.0f')+' MB: more than one solid block can hold (NSIS stops at 2 GB), '
                         'so each file is compressed on its own. The setup file is larger.',flush=True)
    run([nsis,'/V3',stage/'aurexa_setup.nsi'],stage,environment)
    installers=list(stage.glob('AeloViewer_*_Setup.exe'))
    if len(installers)!=1 or installers[0].stat().st_size<1024:
        raise RuntimeError('NSIS did not produce the expected Aelo setup executable.')
    # Prepare both deliverables before moving either into dist.
    stem=installers[0].stem.removesuffix('_Setup')
    source_zip=stage/(stem+'_Source.zip');export_source(source,kit,source_zip)
    release=kit/'dist'/stem;release.mkdir(parents=True,exist_ok=True)
    sums={}
    for f in (installers[0],source_zip):
        target=release/f.name
        if stage in target.resolve().parents:
            raise RuntimeError('Installer release destination is inside the temporary staging folder.')
        shutil.copy2(f,target)
        sums[f.name]=file_sha256(f)
        if file_sha256(target)!=sums[f.name]:
            raise RuntimeError(f'Release copy failed verification: {target}. Original files retained in {stage}.')
    (release/'SHA256SUMS.txt').write_text(''.join(h+'  '+n+'\n' for n,h in sums.items()),encoding='utf-8')
    (release/'READ_ME.txt').write_text('Aelo Viewer '+number+'\n\n'
        'Publish it on the website as version '+number+'. Any newer number makes everyone update again and again.\n\n'
        'Run the Setup.exe to install. No Python, Git or Visual Studio is needed by recipients.\n'
        'The Source.zip is matching source for users/developers; keep it available beside the installer.\n'
        'This software is not provided or supported by Linden Lab, the makers of Second Life.\n'
        'This build is unsigned unless the distributor signs it separately.\n'
        'Before public release: test on a clean Windows PC and publish support/privacy disclosures.\n',encoding='utf-8')
    _clear_installer_stage(work,stage,created)
    print('\nINSTALLER CREATED: '+str(release/installers[0].name),flush=True)
    print('This is Aelo '+number+'. Publish it on the website as '+number+', not a newer number.',flush=True)
    print('Matching source and checksums: '+str(release),flush=True)
    print('Test installation, login and uninstall on a clean Windows PC before sharing widely.',flush=True)
    return release
