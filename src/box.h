/* The game's message box: filled in by jni.c, shown and answered by boot.c. */
struct Box { int open, tag, buttons; char title[64], text[256], button[4][24]; };
extern struct Box box;
