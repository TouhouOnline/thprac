import {spawn} from 'node:child_process';
import {readFileSync, mkdirSync} from 'node:fs';
import {basename, dirname, resolve} from 'node:path';

export function practiceSources({
  workspace, game, common = resolve(workspace, '../../common'), manifestPath,
  gate = '::THPrac::Sdl::enabled', hostHeader,
}, {hooks, headerInputs}) {
  const imgui = resolve(common, 'third_party/imgui');
  const purple = resolve(common, 'third_party/thprac/thprac/src/thprac');
  const plan = resolve(purple, 'portable/sources.json');
  const manifest = JSON.parse(readFileSync(plan, 'utf8'));
  const recipe = manifestPath ? JSON.parse(readFileSync(manifestPath, 'utf8')) : manifest.games[game];
  if (!recipe) throw Error('Missing practice source manifest for ' + game);
  const plugins = (recipe.plugins ?? ['thprac_' + game]).map(unit => resolve(purple, unit + '.cpp'));
  const [plugin, ...extensions] = plugins;
  const units = new Map();
  for (const group of [recipe.game, recipe.host, recipe.web]) {
    for (const [file, header] of Object.entries(group ?? {})) {
      const source = resolve(workspace, file + '.cpp');
      if (units.has(source)) throw Error('Duplicate hook translation unit ' + source);
      const alias = recipe.headers?.[header];
      units.set(source, alias ? resolve(dirname(manifestPath ?? plan), alias) : resolve(workspace, header + '.hpp'));
    }
  }
  const selected = name => !recipe.drawData || (name !== 'portable/sdl' &&
    name !== 'backends/imgui_impl_opengl3' && (recipe.textures || name !== 'thprac_games_SSS'));
  const sources = [...plugins, ...(recipe.sources ?? manifest.sources).filter(selected).map(name => resolve(purple, name + '.cpp')),
    ...manifest.imgui.filter(selected).map(name => resolve(imgui, name + '.cpp'))];
  const libraries = [imgui, purple, resolve(purple, '../3rdParties/rapidjson/include'),
    resolve(purple, '../3rdParties/rapidcsv')];
  const local = (recipe.includes ?? ['web/cpp/game', 'web/cpp/sdl', 'portable/sdl', 'desktop'])
    .map(name => resolve(workspace, name));
  const includes = manifestPath ? [...local, hooks, ...libraries] : [hooks, ...libraries, ...local];
  const host = hostHeader ?? resolve(purple, 'portable/sdl.hpp');
  const bindingHeaders = (recipe.bindingHeaders ?? []).map(path => resolve(workspace, path));
  const headers = [plan, ...(manifestPath ? [manifestPath, host] : []), import.meta.filename, ...bindingHeaders, resolve(imgui, 'imgui_user.inl'),
    ...headerInputs(...libraries), ...['CMakeLists.txt', 'bind.py', 'hooks.hpp', 'main.cpp', 'rewrite.hpp']
      .map(name => resolve(hooks, name))];
  const flags = [...(recipe.font ? ['-DTHPRAC_INSTALLED_FONT=1'] : []),
    ...(recipe.drawData ? ['-DTHPRAC_DRAW_DATA=1','-DTHPRAC_MEMORY_FONT=1'] : []),
    ...(recipe.textures ? ['-DTHPRAC_DRAW_TEXTURES=1'] : []),
    '-DTHPRAC_PORTABLE=1', '-DIMGUI_DISABLE_WIN32_FUNCTIONS', '-DIMGUI_IMPL_OPENGL_ES3',
    '-DNOMINMAX', '-DWIN32_LEAN_AND_MEAN', '-sUSE_FREETYPE=1', ...includes.map(dir => '-I' + dir)];

  async function bind({out, emcc, env, python, flags, run, originals}) {
    const setting = game.toUpperCase() + '_HOOK_BINDER';
    const tool = env[setting] || env.THPRAC_HOOK_BINDER;
    if (!tool) throw Error('Build tools/cpp-hooks and set ' + setting + ' to its host executable');
    const bound = resolve(out, 'bound');
    mkdirSync(bound, {recursive: true});
    const index = resolve(bound, 'source_hooks.hpp');
    const sysroot = resolve(env.EM_CACHE || resolve(dirname(emcc), 'cache'), 'sysroot');
    const cxx = resolve(dirname(emcc), process.platform === 'win32' ? 'em++.bat' : 'em++');
    const hosts = [...units.keys()];
    const replacements = new Map(hosts.map(source => [source, resolve(bound, basename(source))]));
    if (new Set(replacements.values()).size !== hosts.length) throw Error('Ambiguous hook translation unit');
    for (const source of hosts) {
      if (!originals.includes(source)) throw Error('Missing hook translation unit ' + source);
    }
    const options = ['--cxx', cxx, '--target=wasm32-unknown-emscripten', '--sysroot=' + sysroot,
      '-DEMSCRIPTEN=1', '-include', 'emscripten/version.h', '-isystem', resolve(sysroot, 'include/freetype2'),
      '-fno-access-control', ...flags.filter(flag => flag.startsWith('-I') || flag.startsWith('-D'))];
    const weave = (input, output, args) => new Promise((accept, reject) => {
      const child = spawn(python, ['-B', resolve(hooks, 'bind.py'), resolve(tool), input, output, ...args, ...options],
        {env, windowsHide: true, stdio: ['ignore', 'inherit', 'inherit']});
      child.once('error', reject);
      child.once('exit', code => code === 0 ? accept() : reject(Error('Hook binding failed for ' + input)));
    });
    await run([...flags.filter(flag => flag.startsWith('--use-port=') || flag === '-sUSE_FREETYPE=1'),
      '-x', 'c++', '-fsyntax-only', '-']);
    await weave(plugin, index, [...extensions.flatMap(file => ['--plugin', file]),
      ...hosts.flatMap(source => ['--host', source])]);
    const jobs = Math.max(1, Math.min(4, Number(env.TH_BUILD_JOBS) || 4));
    for (let i = 0; i < hosts.length; i += jobs) {
      await Promise.all(hosts.slice(i, i + jobs).map(file => weave(file, replacements.get(file),
        ['--header', host, '--header', units.get(file),
          ...bindingHeaders.flatMap(path => ['--header', path]), '--header', index,
          '--gate', gate])));
    }
    return replacements;
  }
  const privateFlags = file => file === plugin || (units.has(file) && recipe.private?.includes(basename(file, '.cpp')))
    ? ['-fno-access-control'] : [];
  return {sources, headers, flags, plugin, bind, privateFlags};
}
