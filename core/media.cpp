// media: see media.h
#include "media.h"
#include <string.h>

namespace gl {

int wlen(const wch* s) { int n = 0; while (s[n]) n++; return n; }

static wch lowerW(wch c) { return (c >= 'A' && c <= 'Z') ? (wch)(c + 32) : c; }

int wcmpNoCase(const wch* a, int an, const wch* b, int bn)
{
    int n = an < bn ? an : bn;
    for (int i = 0; i < n; i++)
    {
        wch x = lowerW(a[i]), y = lowerW(b[i]);
        if (x != y) return x < y ? -1 : 1;
    }
    return an == bn ? 0 : (an < bn ? -1 : 1);
}

static bool extIs(const wch* e, int n, const char* x)
{
    int xl = (int)strlen(x);
    if (n != xl) return false;
    for (int i = 0; i < n; i++) if (lowerW(e[i]) != (wch)x[i]) return false;
    return true;
}

int kindFromName(const wch* aName, int aLen)
{
    int dot = -1;
    for (int i = aLen - 1; i >= 0; i--) if (aName[i] == '.') { dot = i; break; }
    if (dot < 0) return -1;
    const wch* e = aName + dot + 1;
    int n = aLen - dot - 1;
    static const char* const photo[] = { "jpg", "jpeg", "jpe", "png", "gif", "bmp", 0 };
    static const char* const video[] = { "mp4", "3gp", "3g2", "m4v", "mov", "avi", "mkv", "wmv", "divx", "flv", "rm", "rmvb", 0 };
    for (int i = 0; photo[i]; i++) if (extIs(e, n, photo[i])) return kPhoto;
    for (int i = 0; video[i]; i++) if (extIs(e, n, video[i])) return kVideo;
    return -1;
}

Library::Library() : m_prefs(0) {}
Library::~Library() {}

void Library::clear()
{
    m_items.clear();
    m_folders.clear();
    m_pool.clear();
    m_hash.clear();
    m_albumOf.clear();
    m_albumNames.clear();
    m_albumJunk.clear();
    m_albumHide.clear();
    m_itemHide.clear();
}

u32 Library::addString(const wch* s, int aLen)
{
    u32 off = (u32)m_pool.size();
    // s may point into the pool itself (an album name taken from a folder
    // path), so remember its offset and re-derive it after the pool grows
    const wch* base = m_pool.size() ? &m_pool[0] : 0;
    bool inside = base && s >= base && s < base + m_pool.size();
    int from = inside ? (int)(s - base) : 0;
    if (!m_pool.reserve(m_pool.size() + aLen + 1)) return 0;
    if (inside) s = &m_pool[0] + from;
    for (int i = 0; i < aLen; i++) m_pool.push(s[i]);
    m_pool.push(0);
    return off;
}

int Library::addFolder(const wch* aPath, int aLen)
{
    // scanners add folders in order: the last one is the usual hit
    for (int f = m_folders.size() - 1; f >= 0 && f >= m_folders.size() - 4; f--)
    {
        const wch* p = folderPath(f);
        int pl = wlen(p);
        if (wcmpNoCase(p, pl, aPath, aLen) == 0) return f;
    }
    for (int f = 0; f < m_folders.size() - 4; f++)
    {
        const wch* p = folderPath(f);
        if (wcmpNoCase(p, wlen(p), aPath, aLen) == 0) return f;
    }
    m_folders.push(addString(aPath, aLen));
    return m_folders.size() - 1;
}

int Library::addItem(const MediaItem& aItem, const wch* aName, int aLen)
{
    MediaItem it = aItem;
    it.name = addString(aName, aLen);
    m_items.push(it);
    return m_items.size() - 1;
}

int Library::path(int i, wch* aOut, int aMax) const
{
    const wch* f = folderPath(m_items[i].folder);
    const wch* n = name(i);
    int fl = wlen(f), nl = wlen(n);
    if (fl + nl + 1 > aMax) return -1;
    memcpy(aOut, f, fl * sizeof(wch));
    memcpy(aOut + fl, n, nl * sizeof(wch));
    aOut[fl + nl] = 0;
    return fl + nl;
}

static u64 hashPath(const wch* f, int fl, const wch* n, int nl)
{
    u64 h = 0xcbf29ce484222325ULL;
    for (int i = 0; i < fl; i++) { wch c = lowerW(f[i]); h = fnv64(&c, 2, h); }
    for (int i = 0; i < nl; i++) { wch c = lowerW(n[i]); h = fnv64(&c, 2, h); }
    return h;
}

u64 Library::pathKey(int i) const
{
    const wch* f = folderPath(m_items[i].folder);
    const wch* n = name(i);
    return hashPath(f, wlen(f), n, wlen(n));
}

u64 Library::key(int i) const
{
    u64 h = pathKey(i);
    const MediaItem& it = m_items[i];
    h = fnv64(&it.size, sizeof(it.size), h);
    h = fnv64(&it.time, sizeof(it.time), h);
    return h ? h : 1;
}

// ---- sort: merge sort of indices (no qsort: needs no global comparator context)
namespace {
struct ByTime
{
    const Library* lib;
    bool less(int a, int b) const   // a before b
    {
        const MediaItem& x = lib->item(a);
        const MediaItem& y = lib->item(b);
        if (x.time != y.time) return x.time > y.time;
        const wch* nx = lib->name(a);
        const wch* ny = lib->name(b);
        int c = wcmpNoCase(nx, wlen(nx), ny, wlen(ny));
        if (c) return c > 0;
        return a < b;
    }
};

template <class C> void mergeSort(int* a, int* tmp, int n, const C& c)
{
    if (n < 2) return;
    if (n < 12)
    {
        for (int i = 1; i < n; i++)
        {
            int v = a[i], j = i - 1;
            while (j >= 0 && c.less(v, a[j])) { a[j + 1] = a[j]; j--; }
            a[j + 1] = v;
        }
        return;
    }
    int h = n / 2;
    mergeSort(a, tmp, h, c);
    mergeSort(a + h, tmp, n - h, c);
    int i = 0, j = h, k = 0;
    while (i < h && j < n) tmp[k++] = c.less(a[j], a[i]) ? a[j++] : a[i++];
    while (i < h) tmp[k++] = a[i++];
    while (j < n) tmp[k++] = a[j++];
    memcpy(a, tmp, n * sizeof(int));
}
} // namespace

void Library::sort()
{
    int n = m_items.size();
    Vec<int> order, tmp;
    if (order.resize(n) && tmp.resize(n))
    {
        for (int i = 0; i < n; i++) order[i] = i;
        ByTime c;
        c.lib = this;
        mergeSort(order.data(), tmp.data(), n, c);
        Vec<MediaItem> sorted;
        if (sorted.resize(n))
        {
            for (int i = 0; i < n; i++) sorted[i] = m_items[order[i]];
            m_items.swap(sorted);
        }
    }
    index();
    buildAlbums();
}

void Library::index()
{
    int n = m_items.size();
    int cap = 64;
    while (cap < n * 2) cap *= 2;
    m_hash.resize(cap);
    memset(m_hash.data(), 0, cap * sizeof(int));
    for (int i = 0; i < n; i++)
    {
        u32 h = (u32)pathKey(i) & (cap - 1);
        while (m_hash[h]) h = (h + 1) & (cap - 1);
        m_hash[h] = i + 1;
    }
}

int Library::find(const wch* aFolder, int aFolderLen, const wch* aName, int aNameLen) const
{
    int cap = m_hash.size();
    if (!cap) return -1;
    u32 h = (u32)hashPath(aFolder, aFolderLen, aName, aNameLen) & (cap - 1);
    while (m_hash[h])
    {
        int i = m_hash[h] - 1;
        const wch* f = folderPath(m_items[i].folder);
        const wch* n = name(i);
        if (wcmpNoCase(n, wlen(n), aName, aNameLen) == 0 && wcmpNoCase(f, wlen(f), aFolder, aFolderLen) == 0)
            return i;
        h = (h + 1) & (cap - 1);
    }
    return -1;
}

void Library::removeItems(const int* aIdx, int aN)
{
    if (aN <= 0) return;
    Vec<u8> gone;
    if (!gone.resize(m_items.size())) return;
    memset(gone.data(), 0, gone.size());
    for (int i = 0; i < aN; i++) if (aIdx[i] >= 0 && aIdx[i] < m_items.size()) gone[aIdx[i]] = 1;
    int w = 0;
    for (int r = 0; r < m_items.size(); r++) if (!gone[r]) m_items[w++] = m_items[r];
    m_items.resize(w);
    index();
    buildAlbums();
}

void Library::carryFrom(const Library& aOld)
{
    for (int i = 0; i < m_items.size(); i++)
    {
        const wch* f = folderPath(m_items[i].folder);
        const wch* n = name(i);
        int o = aOld.find(f, wlen(f), n, wlen(n));
        if (o < 0) continue;
        const MediaItem& old = aOld.item(o);
        MediaItem& it = m_items[i];
        it.flags = old.flags;
        if (old.size == it.size && old.time == it.time)
        {
            if (!it.w) { it.w = old.w; it.h = old.h; }
            if (!it.durMs) it.durMs = old.durMs;
        }
    }
}

// ---- albums
static bool isDigits(const wch* s, int n) { for (int i = 0; i < n; i++) if (s[i] < '0' || s[i] > '9') return false; return n > 0; }

// "E:\Images\201212\201212A0\" or "E:\Videos\201212\" style camera folders
static bool cameraFolder(const wch* p, int n)
{
    // split into components
    int start[32], len[32], c = 0, s = 0;
    for (int i = 0; i < n && c < 32; i++)
        if (p[i] == '\\') { if (i > s) { start[c] = s; len[c] = i - s; c++; } s = i + 1; }
    for (int k = 1; k < c; k++)
    {
        const wch* x = p + start[k];
        if (len[k] == 6 && isDigits(x, 6))
        {
            const wch* parent = p + start[k - 1];
            if (extIs(parent, len[k - 1], "images") || extIs(parent, len[k - 1], "videos") ||
                extIs(parent, len[k - 1], "camera") || extIs(parent, len[k - 1], "dcim"))
                return true;
        }
    }
    return false;
}

static bool genericName(const wch* s, int n)
{
    return extIs(s, n, "images") || extIs(s, n, "videos") || extIs(s, n, "pictures") ||
           extIs(s, n, "photos") || extIs(s, n, "media");
}

void Library::buildAlbums()
{
    m_albumOf.resize(m_folders.size());
    m_albumNames.clear();
    int camera = -1;
    for (int f = 0; f < m_folders.size(); f++)
    {
        const wch* p = folderPath(f);
        int n = wlen(p);
        if (cameraFolder(p, n))
        {
            if (camera < 0)
            {
                static const wch cam[] = { 'C', 'a', 'm', 'e', 'r', 'a', 0 };
                m_albumNames.push(addString(cam, 6));
                camera = m_albumNames.size() - 1;
            }
            m_albumOf[f] = camera;
            continue;
        }
        // last path component
        int e = n;
        while (e > 0 && p[e - 1] == '\\') e--;
        int b = e;
        while (b > 0 && p[b - 1] != '\\') b--;
        // "E:\WhatsApp\Images\" reads better as "WhatsApp": a generic folder
        // name takes its parent's name, unless the parent is a drive or "Data"
        if (genericName(p + b, e - b) && b > 1)
        {
            int pe = b - 1, pb = pe;
            while (pb > 0 && p[pb - 1] != '\\') pb--;
            int pl = pe - pb;
            if (pl > 2 && !extIs(p + pb, pl, "data")) { b = pb; e = pe; }
        }
        // same display name (e.g. "Images" on C: and E:) -> same album
        int found = -1;
        for (int a = 0; a < m_albumNames.size(); a++)
        {
            const wch* an = albumName(a);
            if (a != camera && wcmpNoCase(an, wlen(an), p + b, e - b) == 0) { found = a; break; }
        }
        if (found < 0)
        {
            m_albumNames.push(addString(p + b, e - b));
            found = m_albumNames.size() - 1;
        }
        m_albumOf[f] = found;
    }
    // an album is junk when every folder in it is (Camera never is)
    int na = m_albumNames.size();
    m_albumJunk.resize(na);
    for (int a = 0; a < na; a++) m_albumJunk[a] = (a != camera);
    for (int f = 0; f < m_folders.size(); f++)
    {
        int a = m_albumOf[f];
        if (m_albumJunk[a])
        {
            const wch* p = folderPath(f);
            if (!junkFolder(p, wlen(p))) m_albumJunk[a] = 0;
        }
    }
    applyPrefs();
}

void Library::applyPrefs()
{
    int na = m_albumNames.size();
    if (!m_albumHide.resize(na) || !m_itemHide.resize(m_items.size())) { m_albumHide.clear(); m_itemHide.clear(); return; }
    for (int a = 0; a < na; a++)
    {
        const wch* n = albumName(a);
        m_albumHide[a] = m_prefs && !m_prefs->shows(n, wlen(n), albumJunk(a));
    }
    bool covers = m_prefs && m_prefs->hideJunk;
    for (int i = 0; i < m_items.size(); i++)
    {
        int f = m_items[i].folder;
        int a = f < m_albumOf.size() ? m_albumOf[f] : -1;
        u8 h = (a >= 0 && a < na) ? m_albumHide[a] : 0;
        if (!h && covers)
        {
            const wch* n = name(i);
            h = junkFileName(n, wlen(n));
        }
        m_itemHide[i] = h;
    }
}

// ---- album prefs and junk rules
static bool wEqA(const wch* s, int n, const char* a)      // case-insensitive, whole
{
    int i = 0;
    for (; i < n && a[i]; i++) if (lowerW(s[i]) != (wch)a[i]) return false;
    return i == n && !a[i];
}

static bool wHasA(const wch* s, int n, const char* a)     // case-insensitive substring
{
    int m = (int)strlen(a);
    for (int i = 0; i + m <= n; i++)
    {
        int k = 0;
        while (k < m && lowerW(s[i + k]) == (wch)a[k]) k++;
        if (k == m) return true;
    }
    return false;
}

static bool wStartsA(const wch* s, int n, const char* a)
{
    int m = (int)strlen(a);
    if (n < m) return false;
    for (int k = 0; k < m; k++) if (lowerW(s[k]) != (wch)a[k]) return false;
    return true;
}

static bool junkPart(const wch* s, int n)
{
    static const char* const contains[] = { "cache", "thumb", "albumart", "artwork", "podcast", "lyric", 0 };
    static const char* const equals[] = { "music", "my music", "songs", "sounds", "audio", "mp3", "ringtones",
        "playlists", "radio", "temp", "tmp", "temporary", "browser", "webkit", "opera", "logs", 0 };
    for (int i = 0; contains[i]; i++) if (wHasA(s, n, contains[i])) return true;
    for (int i = 0; equals[i]; i++) if (wEqA(s, n, equals[i])) return true;
    return false;
}

bool junkFolder(const wch* p, int n)
{
    int s = 0;
    for (int i = 0; i <= n; i++)
        if (i == n || p[i] == '\\' || p[i] == '/')
        {
            if (i > s && junkPart(p + s, i - s)) return true;
            s = i + 1;
        }
    return false;
}

bool junkFileName(const wch* a, int n)
{
    // the name without its extension
    int e = n;
    while (e > 0 && a[e - 1] != '.') e--;
    int b = e > 0 ? e - 1 : n;
    if (wEqA(a, b, "folder") || wEqA(a, b, "cover") || wEqA(a, b, "front") || wEqA(a, b, "albumartsmall"))
        return true;
    if (wStartsA(a, b, "albumart")) return true;      // AlbumArt_{...}_Large.jpg
    if (n > 2 && a[0] == '.' && a[1] == '_') return true;   // ._name.jpg left by a Mac
    return false;
}

int AlbumPrefs::choice(const wch* aName, int aLen) const
{
    for (int i = 0; i < m_e.size(); i++)
        if (wcmpNoCase(m_pool.data() + m_e[i].off, m_e[i].len, aName, aLen) == 0) return m_e[i].choice;
    return -1;
}

bool AlbumPrefs::setChoice(const wch* aName, int aLen, int aChoice)
{
    for (int i = 0; i < m_e.size(); i++)
        if (wcmpNoCase(m_pool.data() + m_e[i].off, m_e[i].len, aName, aLen) == 0)
        {
            if (aChoice < 0) m_e.removeAt(i);      // its name stays in the pool: harmless
            else m_e[i].choice = aChoice ? 1 : 0;
            return true;
        }
    if (aChoice < 0 || aLen <= 0) return true;
    Entry e;
    e.off = m_pool.size();
    e.len = aLen;
    e.choice = aChoice ? 1 : 0;
    if (!m_pool.reserve(m_pool.size() + aLen)) return false;
    for (int i = 0; i < aLen; i++) m_pool.push(aName[i]);
    return m_e.push(e);
}

bool AlbumPrefs::shows(const wch* aName, int aLen, bool aJunk) const
{
    int c = choice(aName, aLen);
    if (c >= 0) return c == 1;
    if (onlyPicked) return false;
    return !(hideJunk && aJunk);
}

static bool putUtf8(Vec<u8>& o, u32 c)
{
    bool ok = true;
    if (c < 0x80) ok = o.push((u8)c);
    else if (c < 0x800) { ok = o.push((u8)(0xC0 | (c >> 6))) && o.push((u8)(0x80 | (c & 63))); }
    else { ok = o.push((u8)(0xE0 | (c >> 12))) && o.push((u8)(0x80 | ((c >> 6) & 63))) && o.push((u8)(0x80 | (c & 63))); }
    return ok;
}

static bool putA(Vec<u8>& o, const char* a)
{
    while (*a) if (!o.push((u8)*a++)) return false;
    return true;
}

bool AlbumPrefs::save(Vec<u8>& o) const
{
    o.clear();
    bool ok = putA(o, "RGALB 1\n") && putA(o, hideJunk ? "junk=1\n" : "junk=0\n") && putA(o, onlyPicked ? "only=1\n" : "only=0\n");
    for (int i = 0; ok && i < m_e.size(); i++)
    {
        ok = o.push(m_e[i].choice ? '+' : '-');
        const wch* s = m_pool.data() + m_e[i].off;
        for (int k = 0; ok && k < m_e[i].len; k++)
        {
            u32 c = s[k];
            if (c == '\n' || c == '\r') c = ' ';
            ok = putUtf8(o, c);
        }
        ok = ok && o.push('\n');
    }
    return ok;
}

bool AlbumPrefs::load(const u8* d, u32 aLen)
{
    hideJunk = true;
    onlyPicked = false;
    clearChoices();
    const char* head = "RGALB 1\n";
    u32 hl = (u32)strlen(head);
    if (aLen < hl || memcmp(d, head, hl) != 0) return false;
    u32 p = hl;
    Vec<wch> name;
    while (p < aLen)
    {
        u32 e = p;
        while (e < aLen && d[e] != '\n') e++;
        const u8* l = d + p;
        u32 n = e - p;
        if (n && l[n - 1] == '\r') n--;
        if (n == 6 && memcmp(l, "junk=", 5) == 0) hideJunk = l[5] == '1';
        else if (n == 6 && memcmp(l, "only=", 5) == 0) onlyPicked = l[5] == '1';
        else if (n > 1 && (l[0] == '+' || l[0] == '-'))
        {
            name.clear();
            for (u32 k = 1; k < n; )
            {
                u32 c = l[k];
                int more = c >= 0xE0 ? 2 : (c >= 0xC0 ? 1 : 0);
                c &= more == 2 ? 0x0F : (more == 1 ? 0x1F : 0x7F);
                k++;
                for (int m = 0; m < more && k < n; m++, k++) c = (c << 6) | (l[k] & 63);
                name.push((wch)c);
            }
            setChoice(name.data(), name.size(), l[0] == '+' ? 1 : 0);
        }
        p = e + 1;
    }
    return true;
}

void Library::listAll(Vec<int>& aOut, int aKind) const
{
    aOut.clear();
    aOut.reserve(m_items.size());
    for (int i = 0; i < m_items.size(); i++)
        if ((aKind < 0 || m_items[i].kind == aKind) && shown(i)) aOut.push(i);
}

void Library::listAlbum(int aAlbum, Vec<int>& aOut) const
{
    aOut.clear();
    for (int i = 0; i < m_items.size(); i++)
        if (m_albumOf[m_items[i].folder] == aAlbum && shown(i)) aOut.push(i);
}

void Library::listFlags(u8 aFlag, Vec<int>& aOut) const
{
    aOut.clear();
    // the Hidden album lists every hidden item; the others leave out hidden albums
    for (int i = 0; i < m_items.size(); i++)
        if ((m_items[i].flags & aFlag) && (aFlag == kFlagHidden || shown(i))) aOut.push(i);
}

static void countAlbums(const Library& aLib, Vec<Album>& aOut, bool aAll)
{
    aOut.clear();
    int na = aLib.albumCount();
    if (!aOut.resize(na)) return;
    for (int a = 0; a < na; a++) { aOut[a].id = a; aOut[a].count = 0; aOut[a].videos = 0; aOut[a].cover = -1; aOut[a].newest = 0; }
    for (int i = 0; i < aLib.count(); i++)
    {
        if (aAll ? (aLib.item(i).flags & kFlagHidden) != 0 : !aLib.shown(i)) continue;
        Album& al = aOut[aLib.albumOf(i)];
        if (al.cover < 0) { al.cover = i; al.newest = aLib.item(i).time; }
        al.count++;
        if (aLib.item(i).kind == kVideo) al.videos++;
    }
    int w = 0;
    for (int a = 0; a < na; a++) if (aOut[a].count) aOut[w++] = aOut[a];
    aOut.resize(w);
}

void Library::allAlbums(Vec<Album>& aOut) const
{
    countAlbums(*this, aOut, true);
    // by name, so the list in Settings is easy to scan
    for (int i = 1; i < aOut.size(); i++)
    {
        Album v = aOut[i];
        const wch* vn = albumName(v.id);
        int j = i - 1;
        while (j >= 0)
        {
            const wch* jn = albumName(aOut[j].id);
            if (wcmpNoCase(jn, wlen(jn), vn, wlen(vn)) <= 0) break;
            aOut[j + 1] = aOut[j];
            j--;
        }
        aOut[j + 1] = v;
    }
}

void Library::albums(Vec<Album>& aOut) const
{
    countAlbums(*this, aOut, false);     // empty ones (all hidden) left out
    // newest first (insertion: few albums)
    for (int i = 1; i < aOut.size(); i++)
    {
        Album v = aOut[i];
        int j = i - 1;
        while (j >= 0 && aOut[j].newest < v.newest) { aOut[j + 1] = aOut[j]; j--; }
        aOut[j + 1] = v;
    }
}

// ---- index file
static const u32 kMagic = 0x58494752;   // "RGIX"
static const u32 kVersion = 1;
enum { kItemBytes = 34 };

bool Library::save(Vec<u8>& o) const
{
    u32 n = m_items.size(), nf = m_folders.size(), np = m_pool.size();
    u32 total = 20 + np * 2 + nf * 4 + n * kItemBytes + 8;
    if (!o.resize(total)) return false;
    u8* p = o.data();
    wr32le(p, kMagic); wr32le(p + 4, kVersion); wr32le(p + 8, n); wr32le(p + 12, nf); wr32le(p + 16, np);
    p += 20;
    for (u32 i = 0; i < np; i++, p += 2) wr16le(p, m_pool[i]);
    for (u32 i = 0; i < nf; i++, p += 4) wr32le(p, m_folders[i]);
    for (u32 i = 0; i < n; i++, p += kItemBytes)
    {
        const MediaItem& it = m_items[i];
        wr64le(p, (u64)it.time); wr32le(p + 8, it.size); wr32le(p + 12, (u32)it.folder); wr32le(p + 16, it.name);
        wr16le(p + 20, it.year); p[22] = it.month; p[23] = it.day; p[24] = it.kind; p[25] = it.flags;
        wr16le(p + 26, it.w); wr16le(p + 28, it.h); wr32le(p + 30, it.durMs);
    }
    wr64le(p, fnv64(o.data(), total - 8));
    return true;
}

bool Library::load(const u8* d, u32 aLen)
{
    clear();
    if (aLen < 28 || rd32le(d) != kMagic || rd32le(d + 4) != kVersion) return false;
    if (rd64le(d + aLen - 8) != fnv64(d, aLen - 8)) return false;
    u32 n = rd32le(d + 8), nf = rd32le(d + 12), np = rd32le(d + 16);
    if (n > 1000000 || nf > 100000 || np > 50000000) return false;
    if ((u64)20 + (u64)np * 2 + (u64)nf * 4 + (u64)n * kItemBytes + 8 != aLen) return false;
    const u8* p = d + 20;
    if (!m_pool.resize(np) || !m_folders.resize(nf) || !m_items.resize(n)) { clear(); return false; }
    for (u32 i = 0; i < np; i++, p += 2) m_pool[i] = rd16le(p);
    if (np && m_pool[np - 1] != 0) { clear(); return false; }
    for (u32 i = 0; i < nf; i++, p += 4)
    {
        m_folders[i] = rd32le(p);
        if (m_folders[i] >= np) { clear(); return false; }
    }
    for (u32 i = 0; i < n; i++, p += kItemBytes)
    {
        MediaItem& it = m_items[i];
        it.time = (i64)rd64le(p); it.size = rd32le(p + 8); it.folder = (i32)rd32le(p + 12); it.name = rd32le(p + 16);
        it.year = rd16le(p + 20); it.month = p[22]; it.day = p[23]; it.kind = p[24]; it.flags = p[25];
        it.w = rd16le(p + 26); it.h = rd16le(p + 28); it.durMs = rd32le(p + 30);
        if (it.folder < 0 || (u32)it.folder >= nf || it.name >= np) { clear(); return false; }
    }
    index();
    buildAlbums();
    return true;
}

// ---- layout
GridLayout::GridLayout() : m_cols(4), m_cell(0), m_gap(0), m_header(0), m_width(0), m_total(0), m_top(0), m_n(0)
{
    memset(m_cellX, 0, sizeof(m_cellX));
}

void GridLayout::build(const Library& aLib, const int* aList, int aN, int aWidth, int aCols, int aGap,
                       int aHeader, int aGroup, int aTop, int aBottom)
{
    if (aCols < 1) aCols = 1;
    if (aCols > 16) aCols = 16;
    m_cols = aCols; m_gap = aGap; m_width = aWidth; m_top = aTop; m_n = aN;
    m_header = aGroup == kGroupNone ? 0 : aHeader;
    m_cell = (aWidth - (aCols - 1) * aGap) / aCols;
    int extra = aWidth - (aCols * m_cell + (aCols - 1) * aGap);
    for (int c = 0; c < aCols; c++) m_cellX[c] = extra / 2 + c * (m_cell + aGap);
    m_secs.clear();
    int y = aTop;
    int rowH = m_cell + aGap;
    for (int p = 0; p < aN;)
    {
        const MediaItem& first = aLib.item(aList[p]);
        Section s;
        s.first = p; s.count = 0; s.y = y; s.year = first.year; s.month = first.month; s.day = first.day;
        s.photos = 0; s.videos = 0;
        while (p < aN)
        {
            const MediaItem& it = aLib.item(aList[p]);
            if (aGroup == kGroupDay && (it.year != s.year || it.month != s.month || it.day != s.day)) break;
            if (aGroup == kGroupMonth && (it.year != s.year || it.month != s.month)) break;
            if (it.kind == kVideo) s.videos++; else s.photos++;
            s.count++;
            p++;
        }
        int rows = (s.count + aCols - 1) / aCols;
        s.h = m_header + rows * rowH;
        y += s.h;
        m_secs.push(s);
    }
    m_total = y + aBottom;
}

void GridLayout::cellRect(int p, int& aX, int& aY, int& aW, int& aH) const
{
    aX = aY = aW = aH = 0;
    int s = -1;
    int lo = 0, hi = m_secs.size() - 1;
    while (lo <= hi)
    {
        int mid = (lo + hi) / 2;
        if (m_secs[mid].first <= p) { s = mid; lo = mid + 1; } else hi = mid - 1;
    }
    if (s < 0 || p >= m_secs[s].first + m_secs[s].count) return;
    int k = p - m_secs[s].first;
    aX = m_cellX[k % m_cols];
    aY = m_secs[s].y + m_header + (k / m_cols) * (m_cell + m_gap);
    aW = m_cell;
    aH = m_cell;
}

int GridLayout::yOf(int p) const
{
    int x, y, w, h;
    cellRect(p, x, y, w, h);
    return y;
}

int GridLayout::sectionAt(int aY) const
{
    int lo = 0, hi = m_secs.size() - 1, s = -1;
    while (lo <= hi)
    {
        int mid = (lo + hi) / 2;
        if (m_secs[mid].y <= aY) { s = mid; lo = mid + 1; } else hi = mid - 1;
    }
    if (s < 0 && m_secs.size()) s = 0;
    return s;
}

int GridLayout::hit(int aX, int aY) const
{
    int s = sectionAt(aY);
    if (s < 0) return -1;
    const Section& sec = m_secs[s];
    int ry = aY - sec.y - m_header;
    if (ry < 0 || aY >= sec.y + sec.h) return -1;
    int rowH = m_cell + m_gap;
    int row = ry / rowH;
    if (ry - row * rowH >= m_cell) return -1;     // in the gap
    int col = -1;
    for (int c = 0; c < m_cols; c++)
        if (aX >= m_cellX[c] && aX < m_cellX[c] + m_cell) { col = c; break; }
    if (col < 0) return -1;
    int k = row * m_cols + col;
    if (k >= sec.count) return -1;
    return sec.first + k;
}

bool GridLayout::range(int aY0, int aY1, int& aFirst, int& aLast) const
{
    if (!m_secs.size() || aY1 <= aY0) return false;
    int rowH = m_cell + m_gap;
    int s0 = sectionAt(aY0);
    int s1 = sectionAt(aY1 - 1);
    if (s0 < 0 || s1 < 0) return false;
    const Section& a = m_secs[s0];
    int r0 = (aY0 - a.y - m_header) / rowH;
    if (aY0 - a.y - m_header < 0) r0 = 0;
    aFirst = a.first + r0 * m_cols;
    if (aFirst >= a.first + a.count) { if (s0 + 1 < m_secs.size()) aFirst = m_secs[s0 + 1].first; else return false; }
    const Section& b = m_secs[s1];
    int ry1 = aY1 - 1 - b.y - m_header;
    if (ry1 < 0) { if (s1 == 0) return false; aLast = b.first - 1; }
    else
    {
        int r1 = ry1 / rowH;
        aLast = b.first + r1 * m_cols + m_cols - 1;
        if (aLast >= b.first + b.count) aLast = b.first + b.count - 1;
    }
    return aLast >= aFirst;
}

// ---- labels
int daysFromCivil(int y, int m, int d)
{
    y -= m <= 2;
    int era = (y >= 0 ? y : y - 399) / 400;
    int yoe = y - era * 400;
    int doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    int doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468;
}

int weekday(int y, int m, int d)
{
    int z = daysFromCivil(y, m, d);   // 1970-01-01 was a Thursday (3 with Monday = 0)
    int w = (z + 3) % 7;
    return w < 0 ? w + 7 : w;
}

static const char* const kMonths[] = { "January", "February", "March", "April", "May", "June", "July",
    "August", "September", "October", "November", "December" };
static const char* const kDays[] = { "Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun" };

static void appendStr(char* o, int max, int& n, const char* s) { while (*s && n < max - 1) o[n++] = *s++; o[n] = 0; }
static void appendInt(char* o, int max, int& n, int v)
{
    char t[12];
    int k = 0;
    if (v < 0) { appendStr(o, max, n, "-"); v = -v; }
    do { t[k++] = (char)('0' + v % 10); v /= 10; } while (v && k < 11);
    while (k && n < max - 1) o[n++] = t[--k];
    o[n] = 0;
}

void sectionLabel(const Section& s, int aGroup, int ty, int tm, int td, char* o, int max)
{
    int n = 0;
    o[0] = 0;
    if (max < 2) return;
    int m = s.month >= 1 && s.month <= 12 ? s.month - 1 : 0;
    if (aGroup == kGroupMonth)
    {
        appendStr(o, max, n, kMonths[m]);
        appendStr(o, max, n, " ");
        appendInt(o, max, n, s.year);
        return;
    }
    int diff = daysFromCivil(ty, tm, td) - daysFromCivil(s.year, s.month, s.day);
    if (diff == 0) { appendStr(o, max, n, "Today"); return; }
    if (diff == 1) { appendStr(o, max, n, "Yesterday"); return; }
    char mon[4] = { kMonths[m][0], kMonths[m][1], kMonths[m][2], 0 };
    if (s.year == ty)
    {
        appendStr(o, max, n, kDays[weekday(s.year, s.month, s.day)]);
        appendStr(o, max, n, ", ");
        appendInt(o, max, n, s.day);
        appendStr(o, max, n, " ");
        appendStr(o, max, n, mon);
        return;
    }
    appendInt(o, max, n, s.day);
    appendStr(o, max, n, " ");
    appendStr(o, max, n, mon);
    appendStr(o, max, n, " ");
    appendInt(o, max, n, s.year);
}

void formatSize(u64 b, char* o, int max)
{
    int n = 0;
    o[0] = 0;
    const char* unit = " KB";
    u64 div = 1024;
    if (b >= 1024ULL * 1024 * 1024) { unit = " GB"; div = 1024ULL * 1024 * 1024; }
    else if (b >= 1024 * 1024) { unit = " MB"; div = 1024 * 1024; }
    else if (b < 1024) { appendInt(o, max, n, (int)b); appendStr(o, max, n, " B"); return; }
    u64 tenths = (b * 10 + div / 2) / div;
    if (tenths >= 100) appendInt(o, max, n, (int)((tenths + 5) / 10));
    else
    {
        appendInt(o, max, n, (int)(tenths / 10));
        appendStr(o, max, n, ".");
        appendInt(o, max, n, (int)(tenths % 10));
    }
    appendStr(o, max, n, unit);
}

void formatDuration(u32 ms, char* o, int max)
{
    int n = 0;
    o[0] = 0;
    u32 s = (ms + 500) / 1000;
    u32 h = s / 3600, m = (s / 60) % 60, sec = s % 60;
    if (h) { appendInt(o, max, n, (int)h); appendStr(o, max, n, ":"); if (m < 10) appendStr(o, max, n, "0"); }
    appendInt(o, max, n, (int)m);
    appendStr(o, max, n, ":");
    if (sec < 10) appendStr(o, max, n, "0");
    appendInt(o, max, n, (int)sec);
}
} // namespace gl
