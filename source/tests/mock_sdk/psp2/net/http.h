#ifndef MOCK_HTTP_H
#define MOCK_HTTP_H
/* Behavioral host mock, not an ABI header. The ARM build uses VitaSDK. */
#define SCE_HTTP_ERROR_INVALID_VALUE 0x804311FEu
#define SCE_HTTP_ERROR_TIMEOUT 0x80431068u
#define SCE_HTTP_VERSION_1_1 1
#define SCE_HTTP_METHOD_GET 0
#define SCE_HTTP_HEADER_OVERWRITE 0
#define SCE_HTTPS_FLAG_SERVER_VERIFY 1u
#define SCE_HTTPS_FLAG_CN_CHECK 4u
#define SCE_HTTPS_FLAG_NOT_AFTER_CHECK 8u
#define SCE_HTTPS_FLAG_NOT_BEFORE_CHECK 16u
#define SCE_HTTPS_FLAG_KNOWN_CA_CHECK 32u
int sceHttpsEnableOption(unsigned);
int sceHttpsGetSslError(int,int*,unsigned*);
int sceHttpInit(unsigned);
int sceHttpTerm(void);
int sceHttpCreateTemplate(const char *,int,int);
int sceHttpSetResolveTimeOut(int,unsigned);
int sceHttpSetResolveRetry(int,int);
int sceHttpSetConnectTimeOut(int,unsigned);
int sceHttpSetSendTimeOut(int,unsigned);
int sceHttpSetRecvTimeOut(int,unsigned);
int sceHttpSetAutoRedirect(int,int);
int sceHttpSetResponseHeaderMaxSize(int,unsigned);
int sceHttpCreateConnectionWithURL(int,const char*,int);
int sceHttpCreateRequestWithURL(int,int,const char*,unsigned long long);
int sceHttpAddRequestHeader(int,const char*,const char*,unsigned);
int sceHttpSendRequest(int,const void*,unsigned);
int sceHttpGetStatusCode(int,int*);
int sceHttpGetAllResponseHeaders(int,char**,unsigned*);
int sceHttpReadData(int,void*,unsigned);
int sceHttpDeleteRequest(int);
int sceHttpDeleteConnection(int);
int sceHttpDeleteTemplate(int);
#endif
