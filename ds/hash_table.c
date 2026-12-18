#include "hash_table.h"

/* TODO(成员 A): 实现链地址法哈希表（字符串哈希、拉链法、负载因子 > 0.75 自动扩容 rehash） */

int ht_init(HashTable *ht, size_t initial_buckets) {
    (void)initial_buckets;
    if (!ht) return -1;
    ht->buckets = NULL;
    ht->bucket_count = 0;
    ht->size = 0;
    return 0;
}

void ht_destroy(HashTable *ht) {
    if (!ht) return;
    ht->buckets = NULL;
    ht->bucket_count = 0;
    ht->size = 0;
}

void ht_clear(HashTable *ht) {
    (void)ht;
}

int ht_put(HashTable *ht, const char *key, int value) {
    (void)ht;
    (void)key;
    (void)value;
    return -1;
}

int ht_get(const HashTable *ht, const char *key, int *out_value) {
    (void)ht;
    (void)key;
    (void)out_value;
    return 0;
}

int ht_remove(HashTable *ht, const char *key) {
    (void)ht;
    (void)key;
    return 0;
}

size_t ht_size(const HashTable *ht) {
    return ht ? ht->size : 0;
}
