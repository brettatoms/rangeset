// Checks that the header compiles and links as C++.
#include "../rangeset.h"

int main() {
    rangeset *rs = rangeset_new(nullptr);
    if (rs == nullptr) return 1;
    rangeset_id id = rangeset_add(rs, 2, 4, RANGESET_END_MOVES, 7);
    rangeset_edit(rs, 4, 0, 3);
    rangeset_range r;
    bool ok = id != 0 && rangeset_query(rs, 7, 7, &r, 1) == 1 && r.id == id &&
              r.start == 2 && r.end == 7 && r.data == 7;
    rangeset_free(rs);
    return ok ? 0 : 1;
}
