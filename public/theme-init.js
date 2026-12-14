(function () {
  try {
    var mode = localStorage.getItem('folio_theme_mode_cache');
    var schemeMeta = document.querySelector('meta[name="color-scheme"]');
    if (schemeMeta) {
      schemeMeta.setAttribute(
        'content',
        mode === 'dark' ? 'dark' : mode === 'light' ? 'light' : 'light dark'
      );
    }
    var cached = localStorage.getItem('folio_theme_dark_cache');
    var dark =
      mode === 'dark' ||
      (mode !== 'light' &&
        (cached === '1' ||
          (cached === null &&
            window.matchMedia &&
            window.matchMedia('(prefers-color-scheme: dark)').matches)));
    if (dark) {
      document.documentElement.classList.add('dark');
      var meta = document.querySelector('meta[name="theme-color"]');
      if (meta) meta.setAttribute('content', '#191919');
    }
  } catch (e) {}
})();
