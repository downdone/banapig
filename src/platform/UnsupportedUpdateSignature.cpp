#include "UpdateSignature.h"
namespace banapig {
// 原语不接受任何签名；应用更新命令在非Windows入口明确返回Unsupported。
bool verifyUpdateSignature(const QByteArray&,const QByteArray&,const QByteArray&,const QByteArray&){return false;}
}
