/* Internal ARM64 Wine host to unixlib protocol, not visible to the guest. */
typedef unsigned long long U64;
enum { RUN=0, GET_STD_HANDLE=1, READ_FILE=2, WRITE_FILE=3, EXIT_PROCESS=4 };
struct gate_request {
    U64 result, handle;
    unsigned operation, count, transferred;
    unsigned char bytes[256];
};
