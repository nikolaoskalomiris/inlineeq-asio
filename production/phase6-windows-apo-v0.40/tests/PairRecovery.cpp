// C2.7: interrupted transaction rehearsal. No registry, services, endpoint,
// candidate files or real manifest. Only CREATE_NEW synthetic checkpoint files.
#include <windows.h>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string>
#include <type_traits>

namespace
{
using Word = std::uint32_t;
// Opaque fixture values stand for exact identities (including type/bytes).
// Absent is deliberately different from a present DWORD zero. Read-only
// guards represent state which a future controller must compare, never edit.
enum Field : Word
{
    File, PreCom, PreApo, PostCom, PostApo, Engine, Sfx, Mfx, Disable,
    Modes, OwnerAndDacl, Installed, OtherReferences, Policy, Count
};
enum Value : Word
{
    Absent, DwordZero, DwordOne, Running, Stopped, ExistingSfx, DriverGfx,
    DefaultLists, OriginalAcl, OriginalBinary, UnchangedPolicy,
    Staged, PreFactory, PreMetadata, PostFactory, PostMetadata, PreRole, PostRole, Foreign
};
using Image = std::array<Value,Count>;
constexpr Image baseline{Absent,Absent,Absent,Absent,Absent,Running,ExistingSfx,DriverGfx,DwordOne,
                         DefaultLists,OriginalAcl,OriginalBinary,Absent,UnchangedPolicy};
struct Edit { Field field; Value before, after; };
// Reverse order first quiesces the trial and removes both associations before
// retiring either class. No running image exposes a partially changed pair.
constexpr Edit edits[]{
    {File,Absent,Staged}, {PreCom,Absent,PreFactory}, {PreApo,Absent,PreMetadata},
    {PostCom,Absent,PostFactory}, {PostApo,Absent,PostMetadata}, {Engine,Running,Stopped},
    {Sfx,ExistingSfx,PreRole}, {Mfx,DriverGfx,PostRole}, {Disable,DwordOne,DwordZero},
    {Engine,Stopped,Running}
};
constexpr Word steps = static_cast<Word>(std::size(edits));
// One start, intent/change/completion for each apply and undo, then seal.
constexpr Word cuts = 2 + 6 * steps;
enum Intent : Word { Idle, Apply, Undo, Sealed };
struct Journal
{
    char run[13]{};
    Word version = 1, number = 0, depth = 0;
    Intent intent = Idle;
    Image before = baseline;
};
struct Checkpoint : Journal
{
    Image current = baseline; // independent resource readback, not in Journal
};
static_assert(std::is_trivially_copyable_v<Checkpoint>);

Image Expected(Word depth)
{
    Image image = baseline;
    for (Word i = 0; i < depth; ++i) image[edits[i].field] = edits[i].after;
    return image;
}

// Check ordering independently of replaying the edit list. A registration
// must not outlive its binary. No other reference may survive retirement.
bool Safe(const Image& x)
{
    const bool pre = x[Sfx] == PreRole, post = x[Mfx] == PostRole;
    if (x[OtherReferences] != Absent || (pre && x[PreApo] != PreMetadata) ||
        (post && x[PostApo] != PostMetadata) || (x[PreApo] != Absent && x[PreCom] != PreFactory) ||
        (x[PostApo] != Absent && x[PostCom] != PostFactory) ||
        ((x[PreCom] != Absent || x[PostCom] != Absent) && x[File] != Staged)) return false;
    return x[Engine] == Stopped || (pre && post && x[Disable] == DwordZero) ||
           (x[Sfx] == ExistingSfx && x[Mfx] == DriverGfx && x[Disable] == DwordOne);
}

bool Matches(const Checkpoint& c, const char* run, Word number)
{
    if (c.version != 1 || c.number != number || std::memcmp(c.run,run,sizeof(c.run)) ||
        c.before != baseline || c.depth > steps || !Safe(c.current)) return false;
    // Only the two images immediately adjacent to a recorded intent are
    // recoverable. A familiar value at the wrong step is still a conflict.
    switch (c.intent)
    {
    case Sealed: return !c.depth && c.current == baseline;
    case Idle: return c.current == Expected(c.depth);
    case Apply: return c.depth < steps && (c.current == Expected(c.depth) || c.current == Expected(c.depth+1));
    case Undo: return c.depth && (c.current == Expected(c.depth) || c.current == Expected(c.depth-1));
    default: return false;
    }
}

// One transition per call. Recheck the complete image even if a previous
// call had already recorded intent. No write on a conflict. An unresolved
// forward intent is reconciled on recovery, never completed by applying it.
bool Next(Checkpoint& c, const char* run, Word number, bool recovering)
{
    if (!Matches(c,run,number)) return false;
    if (c.intent == Sealed) return recovering;
    if (c.intent == Idle)
    {
        if (!recovering && c.depth == steps) return false;
        c.intent = recovering ? (c.depth ? Undo : Sealed) : Apply;
        return true;
    }
    const bool forward = c.intent == Apply;
    if (!forward && !recovering) return false;
    const auto& edit = edits[forward ? c.depth : c.depth-1];
    if (c.current[edit.field] == (forward ? edit.before : edit.after))
    {
        if (recovering && forward) c.intent = Idle; // no mutation reached the fixture
        else c.current[edit.field] = forward ? edit.after : edit.before;
    }
    else
    {
        if (forward) ++c.depth; else --c.depth;
        c.intent = Idle;
    }
    return Matches(c,run,number);
}

// Files are local to the fresh per-run build directory. Fixed-size test
// images are not a production journal format, nor a power-loss simulation.
bool Save(const std::string& path, const void* data, DWORD size)
{
    HANDLE h = CreateFileA(path.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    DWORD written = 0;
    const bool ok = WriteFile(h,data,size,&written,nullptr) && written == size && FlushFileBuffers(h);
    return CloseHandle(h) && ok;
}

template<typename Record>
bool Load(const std::string& path, Record& c)
{
    HANDLE h = CreateFileA(path.c_str(),GENERIC_READ,0,nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    DWORD read = 0;
    LARGE_INTEGER size{};
    const bool ok = GetFileSizeEx(h,&size) && size.QuadPart == sizeof(c) &&
                    ReadFile(h,&c,sizeof(c),&read,nullptr) && read == sizeof(c);
    return CloseHandle(h) && ok;
}

std::string Name(Word cut, bool restored)
{
    return std::string(restored ? "result-" : "cut-") + std::to_string(cut);
}

bool Persist(const std::string& stem, const Checkpoint& c)
{
    const Journal& journal = c;
    return Save(stem + ".journal",&journal,sizeof(journal)) &&
           Save(stem + ".image",&c.current,sizeof(c.current));
}

bool Readback(const std::string& stem, Checkpoint& c)
{
    return Load(stem + ".journal",static_cast<Journal&>(c)) && Load(stem + ".image",c.current);
}

bool Interrupt(const char* run, Word number)
{
    Checkpoint c{};
    std::memcpy(c.run,run,sizeof(c.run));
    c.number = number;
    for (Word i = 0; i < number; ++i)
        if (!Next(c,run,number,i >= 3 * steps)) return false;
    if (!Persist(Name(number,false),c)) return false;
    std::_Exit(27); // no unwinding or caller-side rollback
}

bool UnchangedOnConflict(Checkpoint c, const char* run, Word number)
{
    const auto prior = c;
    return !Next(c,run,number,true) && c.current == prior.current && c.before == prior.before &&
           c.depth == prior.depth && c.intent == prior.intent;
}

bool Recover(const char* run)
{
    Word conflicts = 0;
    for (Word number = 0; number < cuts; ++number)
    {
        Checkpoint c{};
        if (!Readback(Name(number,false),c) || !Matches(c,run,number)) return false;
        // Include untouched metadata, a late reference, and all resources
        // that could have drifted between a successful check and the write.
        for (Word i = 0; i < Count; ++i)
        {
            auto drift = c;
            drift.current[i] = Foreign;
            if (!UnchangedOnConflict(drift,run,number)) return false;
            ++conflicts;
        }
        auto bad = c;
        bad.before[Sfx] = PreRole;
        if (!UnchangedOnConflict(bad,run,number)) return false;
        bad = c; bad.run[0] = 'Z';
        if (!UnchangedOnConflict(bad,run,number)) return false;
        bad = c; bad.depth = UINT32_MAX;
        if (!UnchangedOnConflict(bad,run,number)) return false;
        bad = c; bad.version = 2;
        if (!UnchangedOnConflict(bad,run,number)) return false;
        bad = c; bad.current[Disable] = Absent;
        if (!UnchangedOnConflict(bad,run,number)) return false;
        bad = c; bad.number = (number + 1) % cuts;
        if (!UnchangedOnConflict(bad,run,number)) return false;
        // A complete, plausible image from the same plan still must not be
        // adopted or undone unless the journal authorizes that exact edge.
        bad = c; bad.current = Expected(c.depth <= steps / 2 ? steps : 0);
        if (!UnchangedOnConflict(bad,run,number)) return false;
        conflicts += 7;
        for (Word i = 0; c.intent != Sealed && i < cuts; ++i)
            if (!Next(c,run,number,true)) return false;
        if (c.intent != Sealed || !Persist(Name(number,true),c)) return false;
    }
    std::printf("PAIR_RECOVERY=PASS cuts=%u rejected_conflicts=%u\n",cuts,conflicts);
    return true;
}

bool Audit(const char* run)
{
    for (Word i = 0; i < cuts; ++i)
    {
        Checkpoint c{};
        // A test that accidentally sealed early must not get credit for all
        // crash windows. Check both the journal frontier and the effect of
        // the intended mutation, including before and after the write.
        if (!Readback(Name(i,false),c)) return false;
        const bool reversing = i >= 3 * steps;
        const Word offset = reversing ? i - 3 * steps : i;
        const Word depth = reversing ? steps - offset / 3 : offset / 3;
        const auto phase = (i == cuts - 1) ? Sealed :
                           (offset % 3 == 0 ? Idle : (reversing ? Undo : Apply));
        const Word observed = phase == Sealed || offset % 3 != 2 ? depth :
                              (reversing ? depth - 1 : depth + 1);
        if (c.depth != depth || c.intent != phase || c.current != Expected(observed) || !Safe(c.current))
            return false;
        // Independent expected terminal state. Don't ask the recovery planner
        // whether its own output is correct, or trust its stored baseline.
        if (!Readback(Name(i,true),c) || c.version != 1 || std::memcmp(c.run,run,sizeof(c.run)) ||
            c.number != i || c.intent != Sealed || c.depth || c.before != baseline || c.current != baseline)
            return false;
        if (!Next(c,run,i,true) || c.intent != Sealed || c.depth || c.current != baseline) return false;
    }
    std::printf("PAIR_RECOVERY_AUDIT=PASS exact=%u idempotent=%u WINDOWS_STATE=NOT_TESTED\n",cuts,cuts);
    return true;
}
} // namespace

int main(int argc, char** argv)
{
    if (argc < 3 || std::strlen(argv[2]) != 12 || std::strspn(argv[2],"0123456789abcdef") != 12 ||
        std::filesystem::current_path().filename() != std::string("c27-recovery-") + argv[2]) return 2;
    const std::string mode = argv[1];
    const auto run = argv[2];
    if (mode == "--interrupt" && argc == 4)
    {
        for (Word i = 0; i < cuts; ++i)
            if (std::to_string(i) == argv[3]) return Interrupt(run,i) ? 0 : 1;
        return 2;
    }
    if (argc != 3) return 2;
    if (mode == "--count")
    {
        const auto text = std::to_string(cuts);
        return Save("cuts.txt",text.data(),static_cast<DWORD>(text.size())) ? 0 : 1;
    }
    if (mode == "--recover") return Recover(run) ? 0 : 1;
    if (mode == "--audit") return Audit(run) ? 0 : 1;
    return 2;
}
