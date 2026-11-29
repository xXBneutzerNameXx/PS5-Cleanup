// PS5 Cleanup – ehemaliger Not-Download (28.11.2026). Seit 29.11.2026 (da_Chris86: "den Ersatz-Download-Link kannst du löschen,
// da GitHub wieder funktioniert") gibt es hier keine Dateien mehr: alte Links aus Foren und Beiträgen führen zu GitHub.
const RELEASES = "https://github.com/xXBneutzerNameXx/PS5-Cleanup/releases";
const ALT = new Set(["/ps5cleanup_v1.4.elf", "/PS5-Cleanup-1.4.zip", "/PS5Cleanup_App_1.4.zip"]);
export default {
  async fetch(req) {
    const url = new URL(req.url);
    const ziel = ALT.has(url.pathname) ? RELEASES + "/tag/v1.4" : RELEASES;
    return Response.redirect(ziel, 302);
  },
};
