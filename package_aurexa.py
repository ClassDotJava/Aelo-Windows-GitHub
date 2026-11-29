"""Stage the native manifest, compile NSIS, and export matching source for sharing."""
from pathlib import Path
import hashlib,json,os,shutil,subprocess,tempfile,zipfile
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
    raise RuntimeError('NSIS 3 is missing. Install NSIS from https://nsis.sourceforge.io/Download and run BUILD_INSTALLER.cmd again.')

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
    tracked=subprocess.check_output(['git','ls-files','-z'],cwd=source).decode('utf-8').split('\0')
    names={n for n in tracked if n}
    payload=json.loads((kit/'source-lock.json').read_text(encoding='utf-8'))['prepared_083_themes_sha256']
    names.update(payload)
    for name in sorted(names):
        path=source/name
        if path.is_symlink():raise RuntimeError('Source export refuses symlinks: '+name)
        if not path.is_file():raise RuntimeError('Source export is missing: '+name)
        yield path,'viewer/'+name

def export_source(source,kit,destination):
    with zipfile.ZipFile(destination,'w',zipfile.ZIP_DEFLATED,compresslevel=6) as z:
        for path,name in source_files(source,kit):z.write(path,name)
        # Keep the patch and build instructions required to reproduce this binary.
        z.write(kit/'AELO_VIEWER_DIRECTORY.md','build-kit/AELO_VIEWER_DIRECTORY.md')
        for name in ('build_aurexa.py','package_aurexa.py','source-lock.json','aurexa-native.patch',
                     'BUILD_AUREXA.cmd','BUILD_INSTALLER.cmd','DISTRIBUTE_AUREXA_0_25.txt','LOGIN_ASSETS_FIX_0_26.txt','BEGINNER_HELP_0_27.txt','INSTALLER_UI_FIX_0_28.txt','UI_SPACING_FIX_0_29.txt','LIFE_AND_DESKTOP_0_30.txt','RADIAL_TOOLS_0_32.txt','CAMERA_AND_SPARKLES_0_33.txt'):
            z.write(kit/name,'build-kit/'+name)
        for name in ('aelo_theme_update.py','BUILD_AELO_INCREMENTAL.cmd','INCREMENTAL_BUILDS_0_83.md','VIEWER_REDESIGN_ARCHITECTURE_0_83.md','VIEWER_REDESIGN_IMPLEMENTATION_0_83.md','SHOP_WEBSITE_AND_ACCOUNT_FIX_0_83.md','SHOP_SOURCE_AND_PROFILE_FIX_0_83.md','SHOP_BUY_RECOVERY_0_83.md','TRANSPARENT_SNAPSHOT_FIX_0_83.md','SHOP_SELF_CHECKOUT_0_83.md','NAMETAG_ART_REPAIR_0_83.md','SHOP_CONNECTIONS_AND_TRANSPARENCY_0_83.md','SHOP_CONNECTIONS_TRANSPARENCY_PLAN_0_83.md','ROLEPLAY_AND_STICKERS_0_83.md','MOONVEIL_AND_SNAPSHOT_0_83.md','MOONVEIL_ART_PROMPTS_0_83.md','SHOP_PERFORMANCE_0_83.md','CAMERA_PHOTO_AND_BULK_MESH_0_83.md','CREATOR_MARKETPLACE_0_83.md','SHAPES_CHAT_AND_QUICK_VIEW_0_83.md','CONTACT_AND_STANDARD_THEMES_0_83.md','THEME_UPDATE_0_83.md','build_macos.py','package_macos.py','BUILD_MACOS.command','MACOS_START_HERE.txt','MAC_DEPLOYMENT_GUIDE_0_65.md','PREPARE_MAC_REPOSITORY.py','PREPARE_MAC_REPOSITORY.cmd','VALIDATION_0_65.txt','MAC_TOOLBAR_FIX_0_65_1.txt','MAC_LIVE_PREVIEW_FIX_0_65_2.txt','UPDATE_0_66.txt','UPDATE_0_67.txt','UPDATE_0_67_1.txt', 'UPDATE_0_67_2.txt', 'UPDATE_0_67_3.txt', 'UPDATE_0_67_4.txt', 'UPDATE_0_68.txt', 'UPDATE_0_69.txt', 'UPDATE_0_70.txt', 'UPDATE_0_70_1.txt', 'UPDATE_0_71.txt', 'UPDATE_0_71_1.txt', 'UPDATE_0_72.txt', 'UPDATE_0_73.txt', 'UPDATE_0_74.txt', 'UPDATE_0_74_1.txt', 'UPDATE_0_74_2.txt', 'UPDATE_0_74_3.txt', 'UPDATE_0_75.txt', 'UPDATE_0_76.txt', 'UPDATE_0_80.txt', 'VALIDATION_0_80.txt', 'UPDATE_0_79.txt', 'VALIDATION_0_79.txt', 'BUILD_AELO.cmd', 'START_AELO.cmd', 'UPDATE_0_78.txt', 'VALIDATION_0_78.txt', 'UPDATE_0_77.txt', 'VALIDATION_0_77.txt', 'VALIDATION_0_76.txt', 'VALIDATION_0_75.txt', 'VALIDATION_0_74.txt',
                     '.github/workflows/build-macos.yml','.gitignore','.gitattributes','MAC_BUILD_0_83.md','WINDOWS_BUILD_FIX_0_33_1.txt','DIAMOND_GLINTS_AND_DOCKS_0_34.txt','SPARKLE_BINDING_FIX_0_34_1.txt','SPARKLE_DIAGNOSTICS_0_34_2.txt','CREATOR_WORKSPACE_0_35.txt','LOGIN_BACKGROUNDS_0_36.txt','LOFI_CAFE_0_37.txt','CREATOR_GUIDE_0_38.txt','THEME_LOGIN_POLISH_0_39.txt','INGAME_OVERHAUL_0_40.txt','INVENTORY_WORKSPACE_0_41.txt','LOGIN_HEADER_FIX_0_42.txt','WINDOWS_THEME_AUDIO_0_43.txt','UI_INVENTORY_FIXES_0_44.txt','SHOP_AND_CUTE_THEMES_0_45.txt','CUTE_REDESIGN_0_46.txt','CUTE_REDESIGN_0_46_PREVIEW.png','VOICE_INDICATOR_0_47.txt','WINDOW_RESIZE_AND_PACKER_0_48.txt','CHROME_OVERHAUL_0_49.txt','CHROME_OVERHAUL_0_49_PREVIEW.png','VENDOR_SHOP_0_50.txt','PROFILE_CARD_0_51.txt','BEGINNER_TOUR_0_52.txt','PROFILE_POLISH_0_53.txt','GEM_LIGHTING_0_54.txt','STARTUP_REGISTRATION_FIX_0_54_1.txt', 'LEGACY_REFLECTIONS_0_55.txt', 'PROFILE_AND_SPECULAR_0_56.txt', 'LOW_ENVIRONMENT_SPECULAR_0_57.txt', 'FACET_GLINTS_0_58.txt', 'SHADER_CACHE_REPAIR_0_58_1.txt', 'POSE_STUDIO_0_59.txt', 'POSE_TEXT_BUILD_FIX_0_59_1.txt', 'POSE_CONTROLS_0_60.txt', 'LIVE_PREVIEW_AND_INVENTORY_0_61.txt', 'RECEIVED_ITEMS_AND_SHOP_0_62.txt', 'VALIDATION_0_62.txt', 'PROFILE_COLLECTIONS_0_63.txt', 'UPLOADS_AND_NAME_TAGS_0_64.txt', 'VALIDATION_0_64.txt', 'VALIDATION_0_63.txt'):
            if (kit/name).is_file(): z.write(kit/name,'build-kit/'+name)
        payload=json.loads((kit/'source-lock.json').read_text(encoding='utf-8'))['prepared_083_themes_sha256']
        for name in sorted(payload):
            path=kit/'source'/name
            if path.is_symlink():raise RuntimeError('Source overlay refuses symlinks: '+str(path))
            z.write(path,'build-kit/source/'+name)
        for folder in ('tests','repair-assets','NameTag-Art-Repair-0.83'):
            for path in sorted((kit/folder).rglob('*')):
                if not path.is_file() or '__pycache__' in path.parts or path.suffix=='.pyc':continue
                if path.is_symlink():raise RuntimeError('Source export refuses symlinks: '+str(path))
                z.write(path,'build-kit/'+path.relative_to(kit).as_posix())
        for name in ('shop_workspace.py','shop-ui-common.js','shop-workspace.js','shop-workspace.css','creator-worker.js','owner-workspace.js','WEBSITE_SMOOTHING_AUDIT_0_83.md','test_shop_workspace_083.py','server.py','README.md','START_HERE.txt','LEGACY_SETUP_PRE_083.txt','nametag_art.py','nametag-repair-pack.json','test_nametag_art_083.py','NAMETAG_ART_REPAIR_0_83.md','shop_sessions.py','shop-service.json','SHOP_WEBSITE_AND_ACCOUNT_FIX_0_83.md','test_shop_service_config_083.py','shop_orders.py','SHOP_SELF_CHECKOUT_0_83.md','shop-api-v1.openapi.json','test_direct_shop_083.py','link.html','link.css','link.js','SHOP_CONNECTIONS_AND_TRANSPARENCY_0_83.md','stickers.py','test_stickers_083.py','ROLEPLAY_AND_STICKERS_0_83.md','marketplace.py','marketplace.html','marketplace.css','marketplace.js','appearance.css','appearance.js','owner-studio.css','owner-studio.js','staff_access.py','test_moonveil_083.py','test_packs_067.py','test_marketplace.py','test_staff_081.py','CREATOR_MARKETPLACE_0_83.md','.dockerignore','test_delete_078.py','TEXT_EFFECTS_0_77.txt','test_text_effects_077.py','owner_tools.py','EVENTS_0_75.txt','test_events_075.py','alpha_access.py','test_alpha.py','ALPHA_TESTING_SETUP.txt','admin.html','catalog.json','verify-avatar.lsl','Dockerfile','requirements.txt','SETUP.txt','test_server.py','vendor.lsl','START_VENDOR_HERE.txt','test_vendor.py','test_checkout.py','SETUP_GUI_CHECKOUT_0_62.txt','PROFILE_COLLECTIONS_0_63.txt', 'UPLOADS_AND_NAME_TAGS_0_64.txt', 'VALIDATION_0_64.txt','test_profile_slots.py','CATALOG_IDS_0_63.csv'):
            path=kit/'Decoration-Shop'/name
            if path.is_file(): z.write(path,'build-kit/Decoration-Shop/'+name)
        for path in sorted((kit/'Decoration-Shop/previews').glob('*.png')):
            if path.is_symlink():raise RuntimeError('Shop preview export refuses symlinks: '+str(path))
            if path.is_file():z.write(path,'build-kit/Decoration-Shop/previews/'+path.name)
        for path in sorted((kit/'blender_addon').rglob('*.py')):
            z.write(path,'build-kit/blender_addon/'+path.relative_to(kit/'blender_addon').as_posix())
        for patch in sorted(kit.glob('upgrade-from-*.patch')):
            z.write(patch,'build-kit/'+patch.name)
        z.writestr('README.txt','Matching Aelo source. See build-kit/DISTRIBUTE_AUREXA_0_25.txt.\n'
                   'The complete patched viewer is in viewer/. Build-kit can reproduce it from the pinned upstream revision.\n')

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

def build_installer(kit,source,work,python,environment,run,nsis):
    options=cache_options(source/'build-vc170-64/CMakeCache.txt')
    if options.get('VIEWER_CHANNEL')!='Aelo Viewer':raise RuntimeError('Refusing to package a non-Aelo build.')
    # Fresh directory means an older successful installer can never be mistaken
    # for the output of this attempt. Retain it for diagnosing packaging errors.
    stage=Path(tempfile.mkdtemp(prefix='aurexa-package-',dir=work))
    run(manifest_command(python,source,stage,options),source/'build-vc170-64/newview',environment)
    for name in ('AeloViewer.exe','aurexa.ico','aurexa_setup.nsi','app_settings/settings.xml',
                 'aelo-replay/ffmpeg.exe','aelo-replay/encoder.json','aelo-replay/GPL-3.0.txt','aelo-replay/THIRD_PARTY_NOTICES.txt',
                 'app_settings/aurexa_audio/soft-pop.wav','skins/default/textures/textures.xml','licenses.txt'):
        if not (stage/name).is_file():raise RuntimeError('Installer payload is missing '+name)
    validate_skin_payload(stage,source)
    run([nsis,'/V3',stage/'aurexa_setup.nsi'],stage,environment)
    installers=list(stage.glob('AeloViewer_*_Setup.exe'))
    if len(installers)!=1 or installers[0].stat().st_size<1024:
        raise RuntimeError('NSIS did not produce the expected Aelo setup executable.')
    # Prepare both deliverables before moving either into dist.
    stem=installers[0].stem.removesuffix('_Setup')
    source_zip=stage/(stem+'_Source.zip');export_source(source,kit,source_zip)
    release=kit/'dist'/stem;release.mkdir(parents=True,exist_ok=True)
    for f in (installers[0],source_zip):shutil.copy2(f,release/f.name)
    sums={f.name:file_sha256(f) for f in (installers[0],source_zip)}
    (release/'SHA256SUMS.txt').write_text(''.join(h+'  '+n+'\n' for n,h in sums.items()),encoding='utf-8')
    (release/'READ_ME.txt').write_text('Aelo Viewer alpha release\n\n'
        'Run the Setup.exe to install. No Python, Git or Visual Studio is needed by recipients.\n'
        'The Source.zip is matching source for users/developers; keep it available beside the installer.\n'
        'This software is not provided or supported by Linden Lab, the makers of Second Life.\n'
        'This build is unsigned unless the distributor signs it separately.\n'
        'Before public release: test on a clean Windows PC and publish support/privacy disclosures.\n',encoding='utf-8')
    print('\nINSTALLER CREATED: '+str(release/installers[0].name),flush=True)
    print('Matching source and checksums: '+str(release),flush=True)
    print('Test installation, login and uninstall on a clean Windows PC before sharing widely.',flush=True)
    return release
