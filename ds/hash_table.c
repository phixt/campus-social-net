#include "hash_table.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define HT_MIN_BUCKETS 16

/* 64 位 FNV-1a 字符串哈希：对学号这类前缀相近的短字符串散列均匀 */
static size_t ht_hash_str(const char *key) {
    uint64_t h = 14695981039346656037ULL;
    for (const unsigned char *p = (const unsigned char *)key; *p != '\0'; ++p) {
        h ^= (uint64_t)(*p);
        h *= 1099511628211ULL;
    }
    return (size_t)h;
}

/* 纯 ISO C11 字符串拷贝（避免依赖非标准的 POSIX strdup） */
static char *ht_strdup(const char *s) {
    size_t len = strlen(s) + 1;
    char *copy = (char *)malloc(len);
    if (!copy) return NULL;
    memcpy(copy, s, len);
    return copy;
}

/* 向上取不小于 HT_MIN_BUCKETS 的 2 的幂 */
static size_t ht_normalize_buckets(size_t n) {
    size_t cap = HT_MIN_BUCKETS;
    while (cap < n && cap <= ((size_t)-1) / 2) {
        cap *= 2;
    }
    return cap;
}

/* 扩容并重挂节点指针：直接复用原有 HashNode 与 key，不重复分配字符串 */
static int ht_rehash(HashTable *ht, size_t new_cap) {
    HashNode **new_buckets = (HashNode **)calloc(new_cap, sizeof(HashNode *));
    if (!new_buckets) return -1;

    for (size_t i = 0; i < ht->bucket_count; ++i) {
        HashNode *cur = ht->buckets[i];
        while (cur) {
            HashNode *next = cur->next;
            size_t idx = ht_hash_str(cur->key) % new_cap;
            cur->next = new_buckets[idx];
            new_buckets[idx] = cur;
            cur = next;
        }
    }

    free(ht->buckets);
    ht->buckets = new_buckets;
    ht->bucket_count = new_cap;
    return 0;
}

int ht_init(HashTable *ht, size_t initial_buckets) {
    if (!ht) return -1;
    size_t cap = ht_normalize_buckets(initial_buckets);
    ht->buckets = (HashNode **)calloc(cap, sizeof(HashNode *));
    if (!ht->buckets) {
        ht->bucket_count = 0;
        ht->size = 0;
        return -1;
    }
    ht->bucket_count = cap;
    ht->size = 0;
    return 0;
}

void ht_clear(HashTable *ht) {
    if (!ht || !ht->buckets) return;
    for (size_t i = 0; i < ht->bucket_count; ++i) {
        HashNode *cur = ht->buckets[i];
        while (cur) {
            HashNode *next = cur->next;
            free(cur->key);
            free(cur);
            cur = next;
        }
        ht->buckets[i] = NULL;
    }
    ht->size = 0;
}

void ht_destroy(HashTable *ht) {
    if (!ht) return;
    ht_clear(ht);
    free(ht->buckets);
    ht->buckets = NULL;
    ht->bucket_count = 0;
    ht->size = 0;
}

int ht_put(HashTable *ht, const char *key, int value) {
    if (!ht || !key || !ht->buckets || ht->bucket_count == 0) return -1;

    /* 1. 先查是否已存在：存在则原地覆盖，不触发多余扩容 */
    size_t idx = ht_hash_str(key) % ht->bucket_count;
    for (HashNode *cur = ht->buckets[idx]; cur != NULL; cur = cur->next) {
        if (strcmp(cur->key, key) == 0) {
            cur->value = value;
            return 0;
        }
    }

    /* 2. 负载因子 > 0.75 时翻倍扩容，扩容后重新计算桶索引 */
    if (ht->size + 1 > (ht->bucket_count / 4) * 3) {
        if (ht->bucket_count > SIZE_MAX / 2 ||
            ht_rehash(ht, ht->bucket_count * 2) != 0) {
            return -1;
        }
        idx = ht_hash_str(key) % ht->bucket_count;
    }

    /* 3. 新建节点并头插到对应链表的表头 */
    HashNode *node = (HashNode *)malloc(sizeof(HashNode));
    if (!node) return -1;
    node->key = ht_strdup(key);
    if (!node->key) {
        free(node);
        return -1;
    }
    node->value = value;
    node->next = ht->buckets[idx];
    ht->buckets[idx] = node;
    ht->size++;
    return 0;
}

int ht_get(const HashTable *ht, const char *key, int *out_value) {
    if (!ht || !key || !ht->buckets || ht->bucket_count == 0) return 0;

    size_t idx = ht_hash_str(key) % ht->bucket_count;
    for (const HashNode *cur = ht->buckets[idx]; cur != NULL; cur = cur->next) {
        if (strcmp(cur->key, key) == 0) {
            if (out_value) *out_value = cur->value;
            return 1;
        }
    }
    return 0;
}

int ht_remove(HashTable *ht, const char *key) {
    if (!ht || !key || !ht->buckets || ht->bucket_count == 0) return 0;

    /* 二级指针写法：统一处理删除链表头节点和中间/尾节点，无需特判 prev == NULL */
    size_t idx = ht_hash_str(key) % ht->bucket_count;
    HashNode **pp = &ht->buckets[idx];
    while (*pp) {
        HashNode *cur = *pp;
        if (strcmp(cur->key, key) == 0) {
            *pp = cur->next;
            free(cur->key);
            free(cur);
            ht->size--;
            return 1;
        }
        pp = &cur->next;
    }
    return 0;
}

size_t ht_size(const HashTable *ht) {
    return ht ? ht->size : 0;
}
