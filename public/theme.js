// Runs before first paint (loaded synchronously from <head>) to avoid a theme flash.
;(function () {
  var saved = localStorage.getItem('theme')
  var dark = window.matchMedia('(prefers-color-scheme: dark)').matches
  document.documentElement.dataset.theme = saved || (dark ? 'dark' : 'light')
})()
