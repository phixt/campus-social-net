#ifndef DS_HASH_TABLE_H
#define DS_HASH_TABLE_H

#include <stddef.h>

/* ============================================================================
 * ADT: 链地址法哈希表（Separate Chaining Hash Table）
 * 归属：成员 A
 * 用途：将学号字符串 (const char *) 映射为内部顶点下标 (int vid)
 * 要求：
 *   - 自行实现字符串哈希函数（如 FNV-1a / DJB2）与链地址冲突解决
 *   - 当 load_factor = size / bucket_count > 0.75 时自动扩容 rehash
 *   - 均摊查找/插入/删除复杂度 O(1)
 * ========================================================================== */

typedef struct HashNode {
    char *key;
    int value;
    struct HashNode *next;
} HashNode;

typedef struct HashTable {
    HashNode **buckets;
    size_t bucket_count;
    size_t size;
} HashTable;

/* 返回 0 成功，非 0 失败 */
int ht_init(HashTable *ht, size_t initial_buckets);
void ht_destroy(HashTable *ht);
void ht_clear(HashTable *ht);

/* 插入或更新：若 key 已存在则覆盖 value（或按约定处理）；返回 0 成功，-1 内存不足 */
int ht_put(HashTable *ht, const char *key, int value);

/* 查找：找到返回 1 并写入 *out_value；未找到返回 0 */
int ht_get(const HashTable *ht, const char *key, int *out_value);

/* 删除：删除成功返回 1；未找到返回 0 */
int ht_remove(HashTable *ht, const char *key);

size_t ht_size(const HashTable *ht);

#endif /* DS_HASH_TABLE_H */
