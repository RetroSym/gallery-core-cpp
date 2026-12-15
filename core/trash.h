// Recently Deleted: a photo or video is moved into the app's own trash folder
// and kept for 30 days, so a delete can be undone. The index records where each
// file came from. Times are seconds (any epoch, the phone uses its UTC clock).
#ifndef GL_TRASH_H
#define GL_TRASH_H
#include "gtypes.h"

namespace gl {

enum { kTrashDays = 30, kTrashPathMax = 256 };
const i64 kTrashKeepSecs = (i64)kTrashDays * 24 * 3600;

struct TrashEntry
{
    char original[kTrashPathMax];   // full path it was deleted from (UTF-8)
    char stored[64];                // file name inside the trash folder
    i64 deletedAt;
    u64 size;
};

class Trash
{
public:
    // a unique stored name for this file: "<n>_<original name>" cut to fit
    void storedName(const char* aOriginal, char* aOut);
    bool add(const char* aOriginal, const char* aStored, i64 aNow, u64 aSize);
    int  count() const { return m_e.size(); }
    const TrashEntry& at(int i) const { return m_e[i]; }
    int  find(const char* aStored) const;
    void remove(int i) { m_e.removeAt(i); }
    // days left before it's deleted for good, rounded up (30 just after deleting, 0 = due now)
    int  daysLeft(int i, i64 aNow) const;
    // indexes of entries past 30 days, newest last; the caller deletes the files
    void expired(i64 aNow, Vec<int>& aOut) const;
    // newest first, for the Recently Deleted album
    void order(Vec<int>& aOut) const;
    u64  totalSize() const;
    // "GTRS" v1 file with a checksum; a bad file loads as empty
    int  save(Vec<u8>& aOut) const;
    bool load(const u8* aBuf, int aLen);
    void clear() { m_e.clear(); m_next = 0; }
    Trash() : m_next(0) {}
private:
    Vec<TrashEntry> m_e;
    u32 m_next;
};

// file name part of a path ("E:\Images\a.jpg" -> "a.jpg")
const char* pathName(const char* aPath);

}  // namespace gl
#endif
