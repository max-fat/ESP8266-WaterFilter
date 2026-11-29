/* Show the version of the firmware offered on this site, not the device version. */
(function () {
  'use strict';
  const output = document.getElementById('availableVersion');
  if (!output) return;
  const url = new URL('manifest.json', document.currentScript.src);
  fetch(url.href, {cache:'no-store'}).then(response => {
    if (!response.ok) throw new Error('HTTP ' + response.status);
    return response.json();
  }).then(manifest => {
    if (typeof manifest.version !== 'string' || !manifest.version.trim()) throw new Error('Missing version');
    output.textContent = manifest.version;
  }).catch(() => { output.textContent = 'не удалось определить'; });
})();
