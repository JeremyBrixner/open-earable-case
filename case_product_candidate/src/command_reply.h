#ifndef CASE_COMMAND_REPLY_H
#define CASE_COMMAND_REPLY_H
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
static inline void case_reply_write(char *buffer, size_t size, const char *text,
	bool request_seen, bool command_reply)
{
	if (command_reply || !request_seen)
		snprintf(buffer, size, "%s", text ? text : "ERR");
}
#endif
