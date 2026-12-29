// Firefox su un PC con 1 GB di RAM: meno processi, meno roba tenuta in memoria, niente grafica 3D (si disegna con il processore).
pref("dom.ipc.processCount", 2);
pref("dom.ipc.processPrelaunch.enabled", false);
pref("fission.autostart", false);
pref("browser.tabs.unloadOnLowMemory", true);
pref("browser.low_commit_space_threshold_percent", 20);
pref("browser.sessionhistory.max_total_viewers", 1);
pref("browser.cache.memory.capacity", 32768);
pref("browser.cache.disk.smart_size.enabled", false);
pref("browser.cache.disk.capacity", 204800);
pref("browser.sessionstore.interval", 60000);
pref("image.mem.surfacecache.max_size_kb", 131072);
pref("gfx.webrender.software", true);
pref("layers.acceleration.disabled", true);
pref("media.hardware-video-decoding.enabled", false);
pref("media.av1.enabled", false);
pref("media.mediasource.vp9.enabled", false);
pref("toolkit.cosmeticAnimations.enabled", false);
pref("general.smoothScroll", false);
pref("accessibility.force_disabled", 1);
pref("network.prefetch-next", false);
pref("network.dns.disablePrefetch", true);
pref("network.http.speculative-parallel-limit", 0);
pref("browser.newtabpage.activity-stream.feeds.topsites", true);
pref("browser.ml.enable", false);
pref("browser.ml.chat.enabled", false);
// si comporta come le altre finestre di Nexus OS
pref("browser.tabs.inTitlebar", 0);
pref("browser.aboutwelcome.enabled", false);
pref("browser.shell.checkDefaultBrowser", false);
pref("browser.download.useDownloadDir", true);
pref("datareporting.policy.dataSubmissionEnabled", false);
pref("toolkit.telemetry.unified", false);
// piu' compatto, come il resto del sistema
pref("browser.uidensity", 1);
pref("browser.compactmode.show", true);
pref("media.cubeb.backend", "alsa");
