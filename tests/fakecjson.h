#ifndef FAKECJSON_H
#define FAKECJSON_H

// The part of cJSON 1.7 that port/OsdJson.cpp uses
// As lenient as cJSON: "01", raw control characters

#include <cstddef>

struct cJSON
{
    cJSON *next = nullptr, *child = nullptr;
    int type = 0;
    char *valuestring = nullptr;
    double valuedouble = 0;
    char *string = nullptr; // name in an object
};

constexpr int cJSON_False = 1, cJSON_True = 2, cJSON_NULL = 4, cJSON_Number = 8, cJSON_String = 16, cJSON_Array = 32,
              cJSON_Object = 64;

cJSON *cJSON_ParseWithLengthOpts(const char *text, std::size_t size, const char **end, int needsEnd);
void cJSON_Delete(cJSON *item);
cJSON *cJSON_GetObjectItemCaseSensitive(const cJSON *object, const char *name);
int cJSON_GetArraySize(const cJSON *array);

inline bool cJSON_IsString(const cJSON *item) { return item && item->type == cJSON_String; }
inline bool cJSON_IsNumber(const cJSON *item) { return item && item->type == cJSON_Number; }
inline bool cJSON_IsBool(const cJSON *item) { return item && (item->type & (cJSON_True | cJSON_False)); }
inline bool cJSON_IsTrue(const cJSON *item) { return item && item->type == cJSON_True; }
inline bool cJSON_IsNull(const cJSON *item) { return item && item->type == cJSON_NULL; }
inline bool cJSON_IsArray(const cJSON *item) { return item && item->type == cJSON_Array; }
inline bool cJSON_IsObject(const cJSON *item) { return item && item->type == cJSON_Object; }

#define cJSON_ArrayForEach(item, array) for (item = (array) ? (array)->child : nullptr; item; item = item->next)

// Items that exist, all threads
int fakeJsonItems();
// Called with each text before it is freed
extern void (*fakeJsonFreed)(const char *text, std::size_t size);

#endif // FAKECJSON_H
