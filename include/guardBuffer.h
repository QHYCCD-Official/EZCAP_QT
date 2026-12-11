#ifndef GUARDBUFFER_H
#define GUARDBUFFER_H

#include <cstddef>

/*
 * 诊断用缓冲分配器：缓冲末尾紧跟一个不可访问的保护页，
 * 一旦有代码写越界，会立刻触发访问违例（而不是等到很久以后堆校验才发现）。
 * 由环境变量 EZCAP_GUARD_BUFFERS=1 打开，默认关闭、行为与 new[] 等价。
 */
bool guardBuffersEnabled();

void *guardAlloc(size_t bytes);
void  guardFree(void *ptr);

#endif // GUARDBUFFER_H
