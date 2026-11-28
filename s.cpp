const char* msg() { static const char* m = "hi"; return m; }
int g = 5; int* pg() { return &g; }
