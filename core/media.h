// media: the photo / video library (portable). The phone's scanner fills a Library from the
// drives, the UI shows it through view lists (arrays of item indices: all photos, one album,
// favourites, videos) laid out by GridLayout into dated sections. The Library is saved as one
// binary index file so the next start shows the grid at once, before the rescan.
#ifndef GL_MEDIA_H
#define GL_MEDIA_H
#include "gtypes.h"

namespace gl {

enum { kPhoto = 0, kVideo = 1 };
// hidden items show only in the Hidden album; edited ones have a recipe file
enum { kFlagFav = 1, kFlagHidden = 2, kFlagEdited = 4 };

typedef unsigned short wch;     // UTF-16 (Symbian TText)

struct MediaItem
{
    i64 time;           // local time, microseconds since 0 AD (Symbian TTime): the sort key
    u32 size;           // bytes
    i32 folder;         // index into the folder table
    u32 name;           // offset of the file name in the name pool (UTF-16, 0-terminated)
    u16 year;
    u8 month, day;      // 1-based
    u8 kind;            // kPhoto / kVideo
    u8 flags;           // kFlag*
    u16 w, h;           // picture size if known (0 = not yet)
    u32 durMs;          // videos: length if known
};

struct Album
{
    int id;             // album index (Library::albumName)
    int count;          // items
    int videos;
    int cover;          // newest item
    i64 newest;
};

// UTF-16 helpers
int wlen(const wch* s);
int wcmpNoCase(const wch* a, int aLen, const wch* b, int bLen);
// media kind from a file name's extension, -1 = not media
int kindFromName(const wch* aName, int aLen);

// ---- which albums show (Settings > Albums). An album's own choice wins; then
// "show only the albums I pick" hides every other one; then "hide music covers
// and caches" hides albums that look like them (junkFolder). Albums are known by
// their display name, as the Albums screen groups them.
class AlbumPrefs
{
public:
    AlbumPrefs() : hideJunk(true), onlyPicked(false) {}
    bool hideJunk;
    bool onlyPicked;
    int choice(const wch* aName, int aLen) const;            // 1 show, 0 hide, -1 none
    bool setChoice(const wch* aName, int aLen, int aChoice);  // -1 forgets it
    void clearChoices() { m_e.clear(); m_pool.clear(); }
    int choices() const { return m_e.size(); }
    bool shows(const wch* aName, int aLen, bool aJunk) const;
    bool save(Vec<u8>& aOut) const;        // small UTF-8 text file
    bool load(const u8* aData, u32 aLen);  // false (and defaults) when unreadable
private:
    struct Entry { u32 off; int len; int choice; };
    Vec<Entry> m_e;
    Vec<wch> m_pool;
};
// a folder path that holds music covers, app caches or other non-photos
// ("E:\Music\Artist\Album\", "...\Cache\", "...\thumbnails\")
bool junkFolder(const wch* aPath, int aLen);
// a picture file a music player or PC left there ("Folder.jpg", "AlbumArt_..._Large.jpg")
bool junkFileName(const wch* aName, int aLen);

class Library
{
public:
    Library();
    ~Library();
    void clear();
    // folder path with the trailing backslash, e.g. "E:\Images\201212\"; returns its index
    int addFolder(const wch* aPath, int aLen);
    // copies the name; aItem.folder must be a valid folder index. Returns the item index.
    int addItem(const MediaItem& aItem, const wch* aName, int aLen);
    // newest first (then by name, newest-name first for burst shots); keeps indices valid
    // only until the next sort
    void sort();
    int count() const { return m_items.size(); }
    const MediaItem& item(int i) const { return m_items[i]; }
    MediaItem& item(int i) { return m_items[i]; }
    int folders() const { return m_folders.size(); }
    const wch* folderPath(int f) const { return m_pool.data() + m_folders[f]; }
    const wch* name(int i) const { return m_pool.data() + m_items[i].name; }
    // full path into aOut (max aMax chars incl. 0); length or -1
    int path(int i, wch* aOut, int aMax) const;
    // thumbnail key: path + size + time (a changed file gets a new key)
    u64 key(int i) const;
    // path-only key (favourites survive edits)
    u64 pathKey(int i) const;
    // item with this folder path + name, -1 = none (hash lookup, after sort() or index())
    int find(const wch* aFolder, int aFolderLen, const wch* aName, int aNameLen) const;
    void index();               // rebuild the lookup table (sort() does it)
    // remove items (deleted files): indices into the current order; keeps the order
    void removeItems(const int* aIdx, int aN);
    // copies per-item data the scanner does not know (size known, fav, w/h/dur) from aOld
    // for items with the same path, size and time
    void carryFrom(const Library& aOld);

    // view lists
    void listAll(Vec<int>& aOut, int aKind = -1) const;          // aKind -1 = photos and videos
    void listAlbum(int aAlbum, Vec<int>& aOut) const;
    void listFlags(u8 aFlag, Vec<int>& aOut) const;
    void albums(Vec<Album>& aOut) const;                         // newest album first
    // albums: one per folder, except the camera's dated folders (\Images\201212\201212A0\ and
    // \Videos\201212\...) which all go into one "Camera" album. Built by sort() / load().
    int albumCount() const { return m_albumNames.size(); }
    const wch* albumName(int a) const { return m_pool.data() + m_albumNames[a]; }
    int albumOf(int aItem) const { return m_albumOf[m_items[aItem].folder]; }
    void buildAlbums();
    // album visibility: the prefs are kept by the caller and must outlive the Library;
    // applied by every buildAlbums(), and again by applyPrefs() after a change
    void setAlbumPrefs(const AlbumPrefs* aPrefs) { m_prefs = aPrefs; applyPrefs(); }
    void applyPrefs();
    bool albumJunk(int a) const { return a >= 0 && a < m_albumJunk.size() && m_albumJunk[a]; }
    bool albumShown(int a) const { return !(a >= 0 && a < m_albumHide.size() && m_albumHide[a]); }
    // in the views: not hidden by the user, not in a hidden album, not a cover file
    bool shown(int i) const
    {
        return !(m_items[i].flags & kFlagHidden) && !(i < m_itemHide.size() && m_itemHide[i]);
    }
    // every album with its count, hidden ones too (for Settings), by name
    void allAlbums(Vec<Album>& aOut) const;

    // index file
    bool save(Vec<u8>& aOut) const;
    bool load(const u8* aData, u32 aLen);
private:
    Library(const Library&);
    Library& operator=(const Library&);
    u32 addString(const wch* s, int aLen);
    Vec<MediaItem> m_items;
    Vec<u32> m_folders;          // pool offsets
    Vec<wch> m_pool;
    Vec<int> m_hash;             // open addressing, item index + 1 (0 = empty)
    Vec<int> m_albumOf;          // per folder
    Vec<u32> m_albumNames;       // pool offsets
    const AlbumPrefs* m_prefs;   // not owned
    Vec<u8> m_albumJunk;         // per album: every folder looks like music / cache
    Vec<u8> m_albumHide;         // per album: hidden by the prefs
    Vec<u8> m_itemHide;          // per item: in a hidden album, or a cover file
};

// ---- grid layout of a view list into dated sections
enum { kGroupDay = 0, kGroupMonth = 1, kGroupNone = 2 };

struct Section
{
    int first;      // position in the view list
    int count;
    int y;          // top of the header in content pixels
    int h;          // header + rows
    u16 year;
    u8 month, day;
    int photos, videos;
};

class GridLayout
{
public:
    GridLayout();
    // aWidth = screen width, aCols per row, aGap between cells, aHeader = section header height
    void build(const Library& aLib, const int* aList, int aN, int aWidth, int aCols, int aGap,
               int aHeader, int aGroup, int aTop = 0, int aBottom = 0);
    int total() const { return m_total; }            // content height
    int cell() const { return m_cell; }
    int cols() const { return m_cols; }
    int sections() const { return m_secs.size(); }
    const Section& section(int i) const { return m_secs[i]; }
    // cell rect of list position p (x, y = top left in content coordinates)
    void cellRect(int p, int& aX, int& aY, int& aW, int& aH) const;
    // list position under a point, -1 = none (header / gap / past the end)
    int hit(int aX, int aY) const;
    // section index at a content y (the one whose header is above it), -1 = none
    int sectionAt(int aY) const;
    // list positions intersecting content rows [aY0, aY1): first, last (inclusive); false = none
    bool range(int aY0, int aY1, int& aFirst, int& aLast) const;
    // content y of a list position's row
    int yOf(int p) const;
private:
    Vec<Section> m_secs;
    int m_cols, m_cell, m_gap, m_header, m_width, m_total, m_top, m_n;
    int m_cellX[16];
};

// "Today", "Yesterday", "Mon, 12 Dec", "12 Dec 2025", "December 2026" (English, ASCII)
void sectionLabel(const Section& aSec, int aGroup, int aTodayY, int aTodayM, int aTodayD, char* aOut, int aMax);
// day of the week 0 = Monday for a Gregorian date
int weekday(int y, int m, int d);
// days since 1970-01-01 for a Gregorian date
int daysFromCivil(int y, int m, int d);
// "1.2 MB", "38 MB", "1.4 GB"
void formatSize(u64 aBytes, char* aOut, int aMax);
// "0:42", "12:05", "1:02:33"
void formatDuration(u32 aMs, char* aOut, int aMax);
}
#endif
