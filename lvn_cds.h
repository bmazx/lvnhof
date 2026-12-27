#ifndef HG_LVN_CUSTOM_DATA_STRUCTURES_H
#define HG_LVN_CUSTOM_DATA_STRUCTURES_H

// assert
#ifndef LVN_CDS_ASSERT
    #define LVN_CDS_ASSERT(x, str) assert((x) && str)
#endif

// memory
#if defined(LVN_CDS_MALLOC) && defined(LVN_CDS_FREE)
// ok
#elif !defined(LVN_CDS_MALLOC) && !defined(LVN_CDS_FREE)
    #define LVN_CDS_MALLOC(sz)    malloc(sz)
    #define LVN_CDS_FREE(ptr)     free(ptr)
#else
    #error "must define both LVN_CDS_MALLOC and LVN_CDS_FREE or neither"
#endif

// config
#define LVN_CDS_RESIZE_MULTIPLIER (2)

// INFO: you can whitelist all data structure and include only the ones you need by defining them
#ifndef LVN_CDS_WHITELIST_INCLUDES
#define LVN_CDS_INCLUDE_ARRAYLIST
#define LVN_CDS_INCLUDE_HASHMAP
#endif // !LVN_CDS_WHITELIST_INCLUDES

#define FNV_OFFSET_BASIS (0xcbf29ce484222325ULL)
#define FNV_PRIME        (0x100000001b3ULL)

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>


// LvnArrayList --------------------------------------------------------------------------------------------------------
// - dynamic array implementation
// - array growth relies on resize multiplier for O(1) amortized appends
// ---------------------------------------------------------------------------------------------------------------------

#ifdef LVN_CDS_INCLUDE_ARRAYLIST

typedef struct LvnArrayList
{
    uint8_t*    pData;       /* the memory of the contiguous array */
    size_t      capacity;    /* the actual size of the memory allocation */
    size_t      size;        /* number of elements currently in the array */
    size_t      stride;      /* stride of the element */
} LvnArrayList;


#ifdef __cplusplus
extern "C" {
#endif

bool     lvn_arrayListCreate(LvnArrayList* al, size_t size, size_t stride);    // creates a new array list, returns true if successful, false otherwise
void     lvn_arrayListDestroy(LvnArrayList* al);                               // destroys the array list
bool     lvn_arrayListReserve(LvnArrayList* al, size_t size);                  // reserves and resizes the memory allocation of the array to the new size of the number of elements in the array; capacity always grows and never shrinks; returns true if capacity changes, false otherwise
bool     lvn_arrayListAppend(LvnArrayList* al, void* elem);                    // appends an element to the end of the array, returns true if element was appended, false otherwise due to error
void*    lvn_arrayListAt(LvnArrayList* al, size_t index);                      // get the element at index, returns a pointer at the index in the memory of the element

#ifdef __cplusplus
}
#endif

#endif // LVN_CDS_INCLUDE_ARRAYLIST

// LvnHashMap ----------------------------------------------------------------------------------------------------------
// - hash map implementation
// - uses open addressing to handle hash collisions
// ---------------------------------------------------------------------------------------------------------------------

#ifdef LVN_CDS_INCLUDE_HASHMAP

#define LVN_HASHMAP_INITIAL_CAPACITY (16)
#define LVN_HASHMAP_LOAD_FACTOR (0.5)
#define LVN_HASHMAP_TOMBSTONE_LOAD_FACTOR (0.75)

#define LVN_HASHMAP_RESULT_FAILURE (0)
#define LVN_HASHMAP_RESULT_SUCCESS (1)
#define LVN_HASHMAP_RESULT_UPDATED (2)

/* NOTE: LvnHashFn must return a hash with the given key,
 *       - a hash must always be the same for the same key
 *       - hashed do not need to be unique, two different keys can return the same hash
 *
 * NOTE: LvnHashCmpFn must return true if the two given keys are equal, false otherwise
 */

typedef uint64_t (*LvnHashFn)(const void* key);
typedef bool (*LvnHashCmpFn)(const void* k1, const void* k2);

typedef enum LvnHashMapState
{
    Lvn_HashMapState_Empty = 0,
    Lvn_HashMapState_Alive,
    Lvn_HashMapState_Tombstone,
} LvnHashMapState;

typedef struct LvnHashMapSlot
{
    LvnHashMapState state;
} LvnHashMapSlot;

/* NOTE: pSlots, pKeys, and pData are allocated separately but all have the same capacity
 *       and share the same indices for hashing
 */

typedef struct LvnHashMap
{
    LvnHashMapSlot*     pSlots;            /* array map of the slots */
    uint8_t*            pKeys;             /* array map of the keys */
    uint8_t*            pData;             /* array map of the elements */
    uint64_t            size;              /* number of alive elements in hashmap */
    uint64_t            capacity;          /* total size of map array */
    uint64_t            stride;            /* stride of element in map */
    uint64_t            keyStride;         /* stride of the key used to hash */
    uint64_t            tombstoneCount;    /* number of removed elements from the hashmap */
    LvnHashFn           hashFn;
    LvnHashCmpFn        cmpFn;
} LvnHashMap;

typedef struct LvnHashMapCreateInfo
{
    uint64_t           stride;       /* stride of the elements */
    uint64_t           keyStride;    /* stride of the keys used to hash */
    LvnHashFn          hashFn;       /* hash function to hash the keys */
    LvnHashCmpFn       cmpFn;        /* compare function used to compare if two keys are equal or not */
} LvnHashMapCreateInfo;


#ifdef __cplusplus
extern "C" {
#endif

uint64_t lvn_hash(uint64_t k);                                                         // SplitMix64 hash given key k
bool     lvn_hashMapCreate(LvnHashMap* hm, const LvnHashMapCreateInfo* createInfo);    // creates a hashmap, returns true if successful, false otherwise
void     lvn_hashMapDestroy(LvnHashMap* hm);                                           // destroys and frees the hashmap
bool     lvn_hashMapResize(LvnHashMap* hm, uint64_t size);                             // resize the hashmap, returns true only if the hashmaps's capacity was changed, false otherwise
int      lvn_hashMapInsert(LvnHashMap* hm, const void* key, const void* elem);         // insert into hashmap, key must be the same type that is given to hashFn and cmpFn and must have the same stride as keyStride. returns one of the hashmap result macros
bool     lvn_hashMapGet(const LvnHashMap* hm, const void* key, void* ret);             // get the value in the hashmap from the key. returns true if a value exists for the given key, false otherwise. ret is a storage buffer where the value's data is copied to the buffer if it exists.
bool     lvn_hashMapRemove(LvnHashMap* hm, const void* key);                           // removes the value from the hashmap given the key, returns true if a value was removed, false otherwise.

#ifdef __cplusplus
}
#endif

#endif // LVN_CDS_INCLUDE_HASHMAP


#ifdef LVN_CDS_IMPL

#include <assert.h>
#include <stdlib.h>
#include <string.h>


// LvnArrayList --------------------------------------------------------------------------------------------------------
#ifdef LVN_CDS_INCLUDE_ARRAYLIST

bool lvn_arrayListCreate(LvnArrayList* al, size_t size, size_t stride)
{
    LVN_CDS_ASSERT(al, "al cannot be null");
    LVN_CDS_ASSERT(stride != 0, "stride cannot be zero");

    uint8_t* pData = (uint8_t*) LVN_CDS_MALLOC(size * stride);
    if (!pData && size) { return false; }

    al->pData = pData;
    al->capacity = size;
    al->size = 0;
    al->stride = stride;

    return true;
}

void lvn_arrayListDestroy(LvnArrayList* al)
{
    LVN_CDS_ASSERT(al, "al cannot be null");
    LVN_CDS_FREE(al->pData);
    al->pData = NULL;
    al->capacity = 0;
    al->size = 0;
    al->stride = 0;
}

bool lvn_arrayListReserve(LvnArrayList* al, size_t size)
{
    if (size <= al->capacity)
        return false;

    if (size > SIZE_MAX / al->stride)
    {
        LVN_CDS_ASSERT(false, "size alloc overflow");
        return false;
    }

    uint8_t* temp = (uint8_t*) LVN_CDS_MALLOC(size * al->stride);
    if (!temp) { return false; }
    memcpy(temp, al->pData, al->size * al->stride);

    LVN_CDS_FREE(al->pData);
    al->pData = NULL;

    al->pData = temp;
    al->capacity = size;

    return true;
}

bool lvn_arrayListAppend(LvnArrayList* al, void* elem)
{
    LVN_CDS_ASSERT(al && elem, "al and elem cannot be null");

    if (al->size >= al->capacity)
    {
        size_t newSize = 1;
        if (al->capacity)
        {
            if (al->capacity > SIZE_MAX / LVN_CDS_RESIZE_MULTIPLIER)
            {
                LVN_CDS_ASSERT(false, "size alloc overflow");
                return false;
            }
            newSize = al->capacity * LVN_CDS_RESIZE_MULTIPLIER;
        }

        if (!lvn_arrayListReserve(al, newSize))
            return false;
    }

    LVN_CDS_ASSERT(al->size < al->capacity, "size is not less than capacity in array list");

    memcpy(&al->pData[al->size * al->stride], elem, al->stride);
    al->size++;

    return true;
}

void* lvn_arrayListAt(LvnArrayList* al, size_t index)
{
    LVN_CDS_ASSERT(al, "al cannot be null");
    LVN_CDS_ASSERT(index < al->size, "index cannot be greater than size of array list");

    return &al->pData[index * al->stride];
}

#endif // LVN_CDS_INCLUDE_ARRAYLIST

// LvnHashMap ----------------------------------------------------------------------------------------------------------
#ifdef LVN_CDS_INCLUDE_HASHMAP

uint64_t lvn_hash(uint64_t k)
{
    // SplitMix64 hash
    k += 0x9e3779b97f4a7c15;
    k = (k ^ (k >> 30)) * 0xbf58476d1ce4e5b9;
    k = (k ^ (k >> 27)) * 0x94d049bb133111eb;
    k = k ^ (k >> 31);
    return k;
}

bool lvn_hashMapCreate(LvnHashMap* hm, const LvnHashMapCreateInfo* createInfo)
{
    LVN_CDS_ASSERT(hm && createInfo, "hm and createInfo cannot be null");
    LVN_CDS_ASSERT(createInfo->stride != 0, "createInfo->stride cannot be zero");
    LVN_CDS_ASSERT(createInfo->keyStride != 0, "createInfo->keyStride cannot be zero");
    LVN_CDS_ASSERT(createInfo->hashFn && createInfo->cmpFn, "createInfo->hashFn and createInfo->cmpFn cannot be null");

    LvnHashMapSlot* pSlots = NULL;
    uint8_t* pData = NULL;
    uint8_t* pKeys = NULL;

    pSlots = (LvnHashMapSlot*) LVN_CDS_MALLOC(LVN_HASHMAP_INITIAL_CAPACITY * sizeof(LvnHashMapSlot));
    if (!pSlots) { goto fail_cleanup; }

    pKeys = (uint8_t*) LVN_CDS_MALLOC(LVN_HASHMAP_INITIAL_CAPACITY * createInfo->keyStride);
    if (!pKeys) { goto fail_cleanup; }

    pData = (uint8_t*) LVN_CDS_MALLOC(LVN_HASHMAP_INITIAL_CAPACITY * createInfo->stride);
    if (!pData) { goto fail_cleanup; }

    memset(pSlots, 0, LVN_HASHMAP_INITIAL_CAPACITY * sizeof(LvnHashMapSlot));

    hm->pSlots = pSlots;
    hm->pKeys = pKeys;
    hm->pData = pData;
    hm->size = 0;
    hm->capacity = LVN_HASHMAP_INITIAL_CAPACITY;
    hm->stride = createInfo->stride;
    hm->keyStride = createInfo->keyStride;
    hm->tombstoneCount = 0;
    hm->hashFn = createInfo->hashFn;
    hm->cmpFn = createInfo->cmpFn;

    LVN_CDS_ASSERT(hm->capacity > 0, "hash map capacity must be greater than zero");

    return true;

fail_cleanup:
    LVN_CDS_FREE(pData);
    LVN_CDS_FREE(pSlots);
    LVN_CDS_FREE(pKeys);
    return false;
}

void lvn_hashMapDestroy(LvnHashMap* hm)
{
    LVN_CDS_ASSERT(hm, "hm cannot be null");
    LVN_CDS_FREE(hm->pData);
    LVN_CDS_FREE(hm->pSlots);
    LVN_CDS_FREE(hm->pKeys);
    hm->pSlots = NULL;
    hm->pKeys = NULL;
    hm->pData = NULL;
    hm->size = 0;
    hm->capacity = 0;
    hm->stride = 0;
    hm->keyStride = 0;
    hm->tombstoneCount = 0;
    hm->hashFn = 0;
    hm->cmpFn = 0;
}

bool lvn_hashMapResize(LvnHashMap* hm, uint64_t size)
{
    LVN_CDS_ASSERT(hm, "hm cannot be null");
    if (size < hm->capacity) { return false; }

    if (size > SIZE_MAX / sizeof(LvnHashMapSlot) ||
        size > SIZE_MAX / hm->keyStride ||
        size > SIZE_MAX / hm->stride)
    {
        return false;
    }

    const uint64_t oldCapacity = hm->capacity;
    LvnHashMapSlot* oldSlots = hm->pSlots;
    uint8_t* oldData = hm->pData;
    uint8_t* oldKeys = hm->pKeys;

    hm->pSlots = NULL;
    hm->pData = NULL;
    hm->pKeys = NULL;

    hm->pSlots = (LvnHashMapSlot*) LVN_CDS_MALLOC(size * sizeof(LvnHashMapSlot));
    if (!hm->pSlots) { goto fail_cleanup; }

    hm->pKeys = (uint8_t*) LVN_CDS_MALLOC(size * hm->keyStride);
    if (!hm->pKeys) { goto fail_cleanup; }

    hm->pData = (uint8_t*) LVN_CDS_MALLOC(size * hm->stride);
    if (!hm->pData) { goto fail_cleanup; }

    memset(hm->pSlots, 0, size * sizeof(LvnHashMapSlot));

    hm->size = 0;
    hm->tombstoneCount = 0;
    hm->capacity = size;

    for (uint64_t i = 0; i < oldCapacity; i++)
    {
        if (oldSlots[i].state == Lvn_HashMapState_Alive)
        {
            int result = lvn_hashMapInsert(hm, &oldKeys[i * hm->keyStride], &oldData[i * hm->stride]);
            LVN_CDS_ASSERT(result == LVN_HASHMAP_RESULT_SUCCESS, "hash map insert failure on map resize");
        }
    }

    LVN_CDS_FREE(oldData);
    LVN_CDS_FREE(oldSlots);
    LVN_CDS_FREE(oldKeys);

    return true;

fail_cleanup:
    LVN_CDS_FREE(hm->pSlots);
    hm->pSlots = oldSlots;
    LVN_CDS_FREE(hm->pData);
    hm->pData = oldData;
    LVN_CDS_FREE(hm->pKeys);
    hm->pKeys = oldKeys;
    return false;
}

int lvn_hashMapInsert(LvnHashMap* hm, const void* key, const void* elem)
{
    LVN_CDS_ASSERT(hm && key && elem, "hm, key, and elem cannot be null");

    if ((hm->size + 1) / (double)hm->capacity > LVN_HASHMAP_LOAD_FACTOR)
    {
        if (hm->capacity > UINT64_MAX / LVN_CDS_RESIZE_MULTIPLIER)
            return LVN_HASHMAP_RESULT_FAILURE;
        if (!lvn_hashMapResize(hm, hm->capacity * LVN_CDS_RESIZE_MULTIPLIER))
            return LVN_HASHMAP_RESULT_FAILURE;
    }
    else if ((hm->size + hm->tombstoneCount + 1) / (double)hm->capacity > LVN_HASHMAP_TOMBSTONE_LOAD_FACTOR)
    {
        if (!lvn_hashMapResize(hm, hm->capacity))
            return LVN_HASHMAP_RESULT_FAILURE;
    }

    LVN_CDS_ASSERT((double)hm->size / hm->capacity <= LVN_HASHMAP_LOAD_FACTOR, "load factor too high in hash map");

    uint64_t hash = hm->hashFn(key) % hm->capacity;

    uint64_t tombstoneIndex = UINT64_MAX;
    bool tombstoneFound = false;

    for (uint64_t i = 0; i < hm->capacity; i++)
    {
        uint64_t index = (hash + i) % hm->capacity;

        if (hm->pSlots[index].state == Lvn_HashMapState_Alive && hm->cmpFn(&hm->pKeys[index * hm->keyStride], key))
        {
            memcpy(&hm->pData[index * hm->stride], elem, hm->stride);
            return LVN_HASHMAP_RESULT_UPDATED;
        }
        else if (hm->pSlots[index].state == Lvn_HashMapState_Tombstone)
        {
            if (!tombstoneFound)
            {
                tombstoneFound = true;
                tombstoneIndex = index;
            }
        }
        else if (hm->pSlots[index].state == Lvn_HashMapState_Empty)
        {
            if (tombstoneFound)
            {
                index = tombstoneIndex;
                hm->tombstoneCount--;
            }

            memcpy(&hm->pData[index * hm->stride], elem, hm->stride);
            memcpy(&hm->pKeys[index * hm->keyStride], key, hm->keyStride);
            hm->pSlots[index].state = Lvn_HashMapState_Alive;
            hm->size++;
            return LVN_HASHMAP_RESULT_SUCCESS;
        }
    }

    if (tombstoneFound)
    {
        memcpy(&hm->pData[tombstoneIndex * hm->stride], elem, hm->stride);
        memcpy(&hm->pKeys[tombstoneIndex * hm->keyStride], key, hm->keyStride);
        hm->pSlots[tombstoneIndex].state = Lvn_HashMapState_Alive;
        hm->size++;
        hm->tombstoneCount--;
        return LVN_HASHMAP_RESULT_SUCCESS;
    }

    return LVN_HASHMAP_RESULT_FAILURE;
}

bool lvn_hashMapGet(const LvnHashMap* hm, const void* key, void* ret)
{
    LVN_CDS_ASSERT(hm && key, "hm and key cannot be null");

    uint64_t hash = hm->hashFn(key) % hm->capacity;

    for (uint64_t i = 0; i < hm->capacity; i++)
    {
        uint64_t index = (hash + i) % hm->capacity;

        if (hm->pSlots[index].state == Lvn_HashMapState_Empty)
            return false;
        else if (hm->pSlots[index].state == Lvn_HashMapState_Tombstone)
            continue;
        else if (hm->pSlots[index].state == Lvn_HashMapState_Alive && hm->cmpFn(&hm->pKeys[index * hm->keyStride], key))
        {
            if (ret)
                memcpy(ret, &hm->pData[index * hm->stride], hm->stride);
            return true;
        }
    }

    return false;
}

bool lvn_hashMapRemove(LvnHashMap* hm, const void* key)
{
    LVN_CDS_ASSERT(hm && key, "hm and key cannot be null");

    uint64_t hash = hm->hashFn(key) % hm->capacity;

    for (uint64_t i = 0; i < hm->capacity; i++)
    {
        uint64_t index = (hash + i) % hm->capacity;

        if (hm->pSlots[index].state == Lvn_HashMapState_Empty)
            return false;
        else if (hm->pSlots[index].state == Lvn_HashMapState_Tombstone)
            continue;
        else if (hm->pSlots[index].state == Lvn_HashMapState_Alive && hm->cmpFn(&hm->pKeys[index * hm->keyStride], key))
        {
            hm->pSlots[index].state = Lvn_HashMapState_Tombstone;
            hm->size--;
            hm->tombstoneCount++;
            return true;
        }
    }

    return false;
}

#endif // LVN_CDS_INCLUDE_HASHMAP

#endif // LVN_CDS_IMPL

#endif // !HG_LVN_CUSTOM_DATA_STRUCTURES_H
