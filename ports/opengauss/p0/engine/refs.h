#pragma once
// As in gx_reachset, track physical references, not business keys or dense
// VID ordinals. An empty entry is safe because X1Ref zero is never valid.
struct RefSet {
    int64 *keys;
    unsigned count, capacity;
    void reset() {
        if (count) memset(keys,0,capacity*sizeof(*keys));
        count=0;
    }
    static uint64 hash(uint64 x) {
        x^=x>>33;
        x*=UINT64_C(0xff51afd7ed558ccd);
        return x^(x>>33);
    }
    bool add(int64 x) {
        if (count*2>=capacity) {
            if (capacity>=(1U<<25)) elog(ERROR,"pgadj: visited set exceeds allocation limit");
            unsigned old=capacity;
            int64 *prev=keys;
            capacity=old ? old*2 : 256;
            keys=(int64*)palloc0(capacity*sizeof(*keys));
            count=0;
            for (unsigned i=0;i<old;i++) if (prev[i]) add(prev[i]);
            if (prev) pfree(prev);
        }
        unsigned i=hash(x)&(capacity-1);
        while (keys[i]) {
            if (keys[i]==x) return false;
            i=(i+1)&(capacity-1);
        }
        keys[i]=x;
        count++;
        return true;
    }
};
