#pragma once

// 语言往返夹具：只用于断言稳定事实（草稿、选中、滚动位置、命令/请求计数、
// 同一控件身份），不写死文案。文案只能作为“当前语言下确实变了”的辅助证据，
// 不作为跨语言不变的期望值。
//
// 用法：
//   LanguageRoundTrip guard;   // 记录进入时语言，离开作用域时恢复
//   QVERIFY(guard.to("en"));   // 切换并处理事件
//   ...                        // 此处只断言与语言无关的事实
//
//   QVERIFY(runInBothLanguages(window, [&] { /* verify */ }));
//
// 典型 verify：QSignalSpy 的命令/请求计数与测量代次、滚动条 value()、model
// 选中行、编辑器草稿文本和控件身份在两次调用间保持一致；不要断言具体译词。
//
// 注意：切换语言会同步发出 Translation::languageChanged，生产 UI 可能重建或
// 就地重译控件。verify 内不要跨语言持有裸控件指针或已捕获的文案；需要比较时
// 重新 findChild。verify 内的 QVERIFY/QCOMPARE 失败只会结束该次 verify，
// 外层仍会继续下一种语言，因此失败后不要叠加依赖。
//
// 进入时语言必须已初始化（测试 initTestCase 通常已 setLanguage）；若为空，
// 析构时无法恢复，夹具不退化为猜测默认值。

#include "common/Translation.h"

#include <QCoreApplication>
#include <QString>
#include <QWidget>

#include <functional>

namespace banapig::test {

class LanguageRoundTrip final {
public:
    LanguageRoundTrip() : previous_(Translation::instance().language()) {}
    ~LanguageRoundTrip() {
        if (!previous_.isEmpty()) Translation::instance().setLanguage(previous_);
        QCoreApplication::processEvents();
    }

    LanguageRoundTrip(const LanguageRoundTrip&) = delete;
    LanguageRoundTrip& operator=(const LanguageRoundTrip&) = delete;

    // 切到 preference 并排空事件；返回 false 表示语言未生效，调用方应中止。
    bool to(const QString& preference) {
        const bool applied = Translation::instance().setLanguage(preference);
        QCoreApplication::processEvents();
        return applied;
    }

private:
    QString previous_;
};

// 依次 en、zh_CN 调用 verify；root 用于在每次断言前冲刷重排/重绘事件。
// 返回 false 表示某次语言切换失败（该次 verify 不执行）；语言恢复由 guard 负责。
inline bool runInBothLanguages(QWidget& root, std::function<void()> verify) {
    LanguageRoundTrip guard;
    for (const auto& language : {QStringLiteral("en"), QStringLiteral("zh_CN")}) {
        if (!guard.to(language)) return false;
        root.update();
        QCoreApplication::processEvents();
        if (verify) verify();
    }
    return true;
}

} // namespace banapig::test
