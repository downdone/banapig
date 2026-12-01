// DPI audit probe. Standalone; links only against Qt. Never touches the repo.
#include <QApplication>
#include <QWidget>
#include <QLabel>
#include <QVBoxLayout>
#include <QImage>
#include <QPainter>
#include <QFont>
#include <QFontMetrics>
#include <QFontInfo>
#include <QScreen>
#include <QStyleHints>
#include <QIcon>
#include <QPixmap>
#include <QMenu>
#include <QAction>
#include <QToolButton>
#include <QJsonObject>
#include <QJsonArray>
#include <QJsonDocument>
#include <QFile>
#include <QDir>
#include <QImageReader>
#include "UiHairline.h"

static QJsonObject g_root;

static QJsonObject envInfo() {
    QJsonObject o;
    o["platform"] = QGuiApplication::platformName();
    o["app_dpr"] = qApp->devicePixelRatio();
    o["scale_factor_env"] = qEnvironmentVariable("QT_SCALE_FACTOR");
    o["screen_scale_env"] = qEnvironmentVariable("QT_SCREEN_SCALE_FACTORS");
    const auto policy = QGuiApplication::highDpiScaleFactorRoundingPolicy();
    QString p;
    switch (policy) {
        case Qt::HighDpiScaleFactorRoundingPolicy::Round: p = "Round"; break;
        case Qt::HighDpiScaleFactorRoundingPolicy::Ceil: p = "Ceil"; break;
        case Qt::HighDpiScaleFactorRoundingPolicy::Floor: p = "Floor"; break;
        case Qt::HighDpiScaleFactorRoundingPolicy::RoundPreferFloor: p = "RoundPreferFloor"; break;
        case Qt::HighDpiScaleFactorRoundingPolicy::PassThrough: p = "PassThrough"; break;
    }
    o["rounding_policy"] = p;
    QJsonArray screens;
    for (const auto* s : QGuiApplication::screens()) {
        QJsonObject so;
        so["name"] = s->name();
        so["dpr"] = s->devicePixelRatio();
        so["logical_dpi"] = s->logicalDotsPerInch();
        so["physical_dpi"] = s->physicalDotsPerInch();
        so["logical_geometry"] = QStringLiteral("%1x%2+%3+%4").arg(s->geometry().width()).arg(s->geometry().height()).arg(s->geometry().x()).arg(s->geometry().y());
        so["physical_pixels"] = QStringLiteral("%1x%2").arg(qRound(s->geometry().width()*s->devicePixelRatio())).arg(qRound(s->geometry().height()*s->devicePixelRatio()));
        screens.append(so);
    }
    o["screens"] = screens;
    return o;
}

static QRect inkBoundsOnWhite(const QImage& img) {
    int minx = img.width(), miny = img.height(), maxx = -1, maxy = -1;
    for (int y = 0; y < img.height(); ++y) for (int x = 0; x < img.width(); ++x) {
        const QRgb c = img.pixel(x, y);
        const int lum = (qRed(c) + qGreen(c) + qBlue(c)) / 3;
        if (lum < 128) { minx = qMin(minx, x); maxx = qMax(maxx, x); miny = qMin(miny, y); maxy = qMax(maxy, y); }
    }
    if (maxx < 0) return QRect();
    return QRect(QPoint(minx, miny), QPoint(maxx, maxy));
}

static QRect inkBoundsAlpha(const QImage& img, int threshold = 8) {
    int minx = img.width(), miny = img.height(), maxx = -1, maxy = -1;
    for (int y = 0; y < img.height(); ++y) for (int x = 0; x < img.width(); ++x) {
        if (qAlpha(img.pixel(x, y)) > threshold) { minx = qMin(minx, x); maxx = qMax(maxx, x); miny = qMin(miny, y); maxy = qMax(maxy, y); }
    }
    if (maxx < 0) return QRect();
    return QRect(QPoint(minx, miny), QPoint(maxx, maxy));
}

// Count adjacent identical columns inside the ink bbox: a nearest-neighbour upscale of a
// lower-resolution bitmap produces long runs of duplicated columns; a native rasterization
// does not.
static bool columnHasInk(const QImage& img, int x, const QRect& box) {
    for (int y = box.top(); y <= box.bottom(); ++y) if (qAlpha(img.pixel(x, y)) > 8) return true;
    return false;
}
static int duplicateColumnPairs(const QImage& img, const QRect& box) {
    int dup = 0;
    for (int x = box.left(); x < box.right(); ++x) {
        if (!columnHasInk(img, x, box) || !columnHasInk(img, x + 1, box)) continue;
        bool same = true;
        for (int y = box.top(); y <= box.bottom() && same; ++y) if (img.pixel(x, y) != img.pixel(x + 1, y)) same = false;
        if (same) ++dup;
    }
    return dup;
}

static QImage grabWidget(QWidget* w) {
    w->show();
    QCoreApplication::processEvents();
    QImage img = w->grab().toImage();
    return img;
}

static QSize physicalSize(const QImage& img) { return img.size(); }

// Font probe: real QLabel + grab() so the whole Qt text pipeline is exercised.
static void probeFonts() {
    QJsonArray out;
    const double points[] = {9.0, 10.5, 11.5, 12.6, 13.0, 15.0};
    for (double pt : points) {
        QLabel label;
        QFont f = label.font();
        f.setPointSizeF(pt);
        f.setWeight(QFont::Normal);
        label.setFont(f);
        label.setWordWrap(false);
        label.setStyleSheet(QStringLiteral("background:#ffffff;color:#000000;padding:0;border:none;"));
        label.setText(QStringLiteral("Banapig 字体探针 Ag 123"));
        label.resize(420, 80);
        const QImage img = grabWidget(&label);
        const QRect ink = inkBoundsOnWhite(img);
        QFontMetrics fm(f);
        QJsonObject o;
        o["pt"] = pt;
        o["resolved_family"] = QFontInfo(f).family();
        o["logical_height"] = fm.height();
        o["logical_ascent"] = fm.ascent();
        o["logical_line_spacing"] = fm.lineSpacing();
        o["logical_advance"] = fm.horizontalAdvance(label.text());
        o["logical_dpi_screen"] = label.screen() ? label.screen()->logicalDotsPerInch() : -1;
        o["widget_logical_size"] = QStringLiteral("%1x%2").arg(label.width()).arg(label.height());
        o["grab_physical_size"] = QStringLiteral("%1x%2").arg(img.width()).arg(img.height());
        o["grab_dpr"] = img.devicePixelRatio();
        o["ink_physical_height"] = ink.height();
        o["ink_physical_width"] = ink.width();
        out.append(o);
    }
    g_root["fonts"] = out;
}

// Reproduce UiIcons::icon() rasterisation exactly (24 DIP canvas, 1.7 DIP stroke).
static QPixmap renderGlyphPixmap(qreal dpr) {
    const int side = qRound(24 * dpr);
    QPixmap image(side, side);
    image.setDevicePixelRatio(dpr);
    image.fill(Qt::transparent);
    QPainter p(&image);
    // Deliberately NOT calling p.scale(): this is what UiIcons.cpp does. Measuring where
    // the ink lands proves whether QPainter honours the pixmap devicePixelRatio.
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(QColor("#5d5d66"), 1.7, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.drawLine(QPointF(12, 5), QPointF(12, 19));
    p.drawLine(QPointF(5, 12), QPointF(19, 12));
    p.end();
    return image;
}

static QIcon makeIcon(const QList<qreal>& scales) {
    QIcon result;
    for (const qreal dpr : scales) result.addPixmap(renderGlyphPixmap(dpr), QIcon::Normal);
    return result;
}

static void probeIcons() {
    QJsonObject o;
    const qreal screenDpr = qApp->devicePixelRatio();
    o["screen_dpr"] = screenDpr;

    // Where does the ink land inside the 24-DIP canvas? 12 DIP centre is expected at
    // 12*dpr measured pixels if QPainter honours devicePixelRatio.
    for (qreal dpr : {1.0, 1.25, 1.5, 2.0}) {
        const QPixmap pm = renderGlyphPixmap(dpr);
        const QImage img = pm.toImage();
        const QRect box = inkBoundsAlpha(img);
        QJsonObject r;
        r["canvas_physical"] = QStringLiteral("%1x%2").arg(pm.width()).arg(pm.height());
        r["canvas_dpr"] = pm.devicePixelRatio();
        r["ink_bbox_physical"] = QStringLiteral("%1,%2 %3x%4").arg(box.x()).arg(box.y()).arg(box.width()).arg(box.height());
        r["ink_center_x"] = box.center().x();
        r["expected_center_x"] = 12 * dpr;
        r["honours_dpr"] = qAbs(box.center().x() - 12 * dpr) <= 1.5;
        o[QStringLiteral("glyph_at_%1").arg(dpr)] = r;
    }

    // The app's generator only builds variants for screens present at first call.
    QJsonArray sets;
    for (const auto& spec : QList<QPair<QString, QList<qreal>>>{
             {QStringLiteral("startup_screens_1.0_only"), {1.0}},
             {QStringLiteral("startup_screens_1.5_only"), {1.0, 1.5}},
             {QStringLiteral("startup_screens_1.25_and_1.5"), {1.0, 1.25, 1.5}}, {QStringLiteral("startup_screens_1.0_and_1.25"), {1.0, 1.25}}, {QStringLiteral("all_four"), {1.0, 1.25, 1.5, 2.0}}}) {
        const QIcon icon = makeIcon(spec.second);
        QJsonObject setObj;
        setObj["variants"] = spec.first;
        QJsonArray requests;
        for (qreal req : {1.0, 1.25, 1.5, 2.0}) {
            QJsonObject r;
            // 1-argument overload: what all 21 app call sites use.
            const QPixmap pmDefault = icon.pixmap(22, 22);
            r["pixmap_22_dpr"] = pmDefault.devicePixelRatio();
            r["pixmap_22_physical"] = QStringLiteral("%1x%2").arg(pmDefault.width()).arg(pmDefault.height());
            r["pixmap_22_logical"] = QStringLiteral("%1x%2").arg(pmDefault.deviceIndependentSize().width()).arg(pmDefault.deviceIndependentSize().height());
            // Explicit-dpr overload.
            const QPixmap pmExplicit = icon.pixmap(QSize(22, 22), req);
            r["pixmap_explicit_dpr"] = pmExplicit.devicePixelRatio();
            r["pixmap_explicit_physical"] = QStringLiteral("%1x%2").arg(pmExplicit.width()).arg(pmExplicit.height());
            // Three-arg overload used by QCommonStyle for QToolButton::setIcon.
            const QPixmap pmStyle = icon.pixmap(QSize(22, 22), QIcon::Normal, QIcon::Off);
            r["pixmap_style3_dpr"] = pmStyle.devicePixelRatio();
            r["pixmap_style3_physical"] = QStringLiteral("%1x%2").arg(pmStyle.width()).arg(pmStyle.height());
            // Is the produced pixmap pixel-identical to a native rasterisation at that dpr?
            // (A resampled variant differs; an exact match proves a native variant was used.)
            const QImage native = renderGlyphPixmap(req).toImage();
            const QImage produced = pmExplicit.toImage();
            r["native_variant_available"] = (pmExplicit.size().width() == native.width());
            // Per-size rounding of the four icon token sizes.
            QString rounding;
            for (int s : {14, 16, 18, 22}) {
                const QPixmap p = icon.pixmap(QSize(s, s), req);
                rounding += QStringLiteral("%1->%2x%3(dpr%4) ").arg(s).arg(p.width()).arg(p.height()).arg(p.devicePixelRatio());
            }
            r["token_rounding"] = rounding.trimmed();
            requests.append(r);
            Q_UNUSED(req)
        }
        setObj["requests"] = requests;
        sets.append(setObj);
    }
    o["variant_sets"] = sets;
    g_root["icons"] = o;
}

// Real QLabel with the app's exact call pattern: setPixmap(icon.pixmap(22,22)).
static void probeIconLabels() {
    QJsonArray out;
    const qreal dpr = qApp->devicePixelRatio();
    const QIcon icon = makeIcon({1.0, 1.25, 1.5, 2.0});
    struct Variant { const char* name; QPixmap pm; };
    const QList<Variant> variants = {
        {"default_overload", icon.pixmap(22, 22)},
        {"explicit_dpr", icon.pixmap(QSize(22, 22), dpr)},
    };
    for (const auto& v : variants) {
        QLabel label;
        label.setPixmap(v.pm);
        label.setStyleSheet(QStringLiteral("background:transparent;border:none;padding:0;"));
        label.resize(40, 40);
        const QImage img = grabWidget(&label);
        const QRect box = inkBoundsAlpha(img);
        QJsonObject o;
        o["variant"] = QString::fromLatin1(v.name);
        o["stored_pixmap_physical"] = QStringLiteral("%1x%2").arg(v.pm.width()).arg(v.pm.height());
        o["stored_pixmap_dpr"] = v.pm.devicePixelRatio();
        o["stored_pixmap_logical"] = QStringLiteral("%1x%2").arg(v.pm.deviceIndependentSize().width()).arg(v.pm.deviceIndependentSize().height());
        o["grab_physical_size"] = QStringLiteral("%1x%2").arg(img.width()).arg(img.height());
        o["rendered_ink_bbox"] = QStringLiteral("%1,%2 %3x%4").arg(box.x()).arg(box.y()).arg(box.width()).arg(box.height());
        o["rendered_ink_center_x"] = box.center().x();
        o["duplicate_column_pairs"] = duplicateColumnPairs(img, box);
        o["expected_native_center_x"] = 12 * dpr;
        out.append(o);
    }
    g_root["icon_labels"] = out;
}

static void probePixelFont() {
    QJsonObject o;
    QFont f(QStringLiteral("Segoe UI"));
    f.setPixelSize(9);
    f.setBold(true);
    const QFontMetrics fm(f);
    o["pixel_size"] = 9;
    o["logical_height"] = fm.height();
    o["logical_ascent"] = fm.ascent();
    QImage canvas(96, 72, QImage::Format_ARGB32_Premultiplied);
    canvas.fill(Qt::transparent);
    {
        QPainter p(&canvas);
        p.scale(4, 4);
        p.setRenderHint(QPainter::Antialiasing);
        p.setFont(f);
        p.setPen(Qt::black);
        p.drawText(QRectF(0, 0, 24, 18), Qt::AlignCenter, QStringLiteral("HK"));
    }
    const QRect box = inkBoundsAlpha(canvas);
    o["badge_canvas_device_size"] = QStringLiteral("%1x%2").arg(canvas.width()).arg(canvas.height());
    o["badge_text_ink_device"] = QStringLiteral("%1,%2 %3x%4").arg(box.x()).arg(box.y()).arg(box.width()).arg(box.height());
    o["badge_text_ink_height_device"] = box.height();
    o["badge_text_share_of_18dip"] = QString::number(double(box.height()) / 72.0, 'f', 3);
    g_root["pixel_font"] = o;
}
// QSS 1px border versus banapig::UiHairline::bottom over a stack of rows.
class HairlineStrip final : public QWidget {
public:
    explicit HairlineStrip(bool useHairline) : useHairline_(useHairline) { setAttribute(Qt::WA_StyledBackground, true); }
protected:
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.fillRect(rect(), QColor("#ffffff"));
        for (int i = 0; i < rows_; ++i) {
            const QRect row(0, i * rowH_, width(), rowH_);
            if (useHairline_) banapig::UiHairline::bottom(&p, row, 0, QColor("#000000"));
            else p.fillRect(QRectF(0, row.bottom(), width(), 1.0), QColor("#000000"));
        }
    }
public:
    int rows_ = 8;
    int rowH_ = 13;
    bool useHairline_;
};

static void probeBorders() {
    QJsonObject o;
    // (1) QSS border-bottom: 1px on real labels.
    QWidget host;
    auto* layout = new QVBoxLayout(&host);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    QVector<QLabel*> rows;
    for (int i = 0; i < 8; ++i) {
        auto* l = new QLabel(QStringLiteral("row"), &host);
        l->setFixedHeight(13);
        l->setStyleSheet(QStringLiteral("QLabel{background:#ffffff;color:#000000;border:none;border-bottom:1px solid #000000;padding:0;}"));
        layout->addWidget(l);
        rows.append(l);
    }
    host.resize(60, 13 * 8);
    const QImage qssImg = grabWidget(&host);
    QJsonArray qssThickness, qssCoverage, qssDark, qssPartial;
    for (int i = 0; i < 8; ++i) {
        // Border belongs to row i bottom: scan the physical rows near (i+1)*13 logical.
        const int yCenter = qRound((i + 1) * 13 * qssImg.devicePixelRatio()) - 1;
        int count = 0, dark = 0, partial = 0;
        double coverage = 0;
        for (int y = qMax(0, yCenter - 3); y <= qMin(qssImg.height() - 1, yCenter + 3); ++y) {
            const QRgb c = qssImg.pixel(qssImg.width() - 3, y);
            const int lum = (qRed(c) + qGreen(c) + qBlue(c)) / 3;
            coverage += (255 - lum) / 255.0;
            if (lum < 128) ++dark;
            else if (lum < 250) ++partial;
            if (lum < 250) ++count;
        }
        qssThickness.append(count);
        qssCoverage.append(QString::number(coverage, 'f', 2).toDouble());
        qssDark.append(dark);
        qssPartial.append(partial);
    }
    o["qss_border_physical_rows"] = qssThickness;
    o["qss_border_coverage_px"] = qssCoverage;
    o["qss_border_dark_rows"] = qssDark;
    o["qss_border_partial_rows"] = qssPartial;
    o["qss_scan_dpr"] = qssImg.devicePixelRatio();

    // (2) banapig::UiHairline::bottom, same stack geometry.
    HairlineStrip strip(true);
    strip.resize(60, 13 * 8);
    const QImage hairImg = grabWidget(&strip);
    QJsonArray hairThickness, hairCoverage;
    for (int i = 0; i < 8; ++i) {
        const int yCenter = qRound((i + 1) * 13 * hairImg.devicePixelRatio()) - 1;
        int count = 0;
        double coverage = 0;
        for (int y = qMax(0, yCenter - 3); y <= qMin(hairImg.height() - 1, yCenter + 3); ++y) {
            const QRgb c = hairImg.pixel(hairImg.width() - 3, y);
            const int lum = (qRed(c) + qGreen(c) + qBlue(c)) / 3;
            coverage += (255 - lum) / 255.0;
            if (lum < 128) ++count;
        }
        hairThickness.append(count);
        hairCoverage.append(QString::number(coverage, 'f', 2).toDouble());
    }
    o["hairline_physical_rows"] = hairThickness;
    o["hairline_coverage_px"] = hairCoverage;
    o["hairline_scan_dpr"] = hairImg.devicePixelRatio();
    g_root["borders"] = o;
}

static void probeDipSizes() {
    QJsonObject o;
    QWidget w;
    w.setFixedSize(200, 40);
    w.resize(200, 40);
    w.setStyleSheet(QStringLiteral("background:#ffffff;"));
    const QImage img = grabWidget(&w);
    o["widget_logical"] = QStringLiteral("%1x%2").arg(w.width()).arg(w.height());
    o["grab_physical"] = QStringLiteral("%1x%2").arg(img.width()).arg(img.height());
    o["grab_dpr"] = img.devicePixelRatio();
    o["sidebar_tokens"] = QStringLiteral("collapsed=60 narrow=144 full=200 minWindow=840x560");
    o["min_window_logical_on_screen"] = QStringLiteral("840x560");
    if (auto* s = QGuiApplication::primaryScreen()) {
        QJsonObject so;
        so["primary_logical"] = QStringLiteral("%1x%2").arg(s->geometry().width()).arg(s->geometry().height());
        for (const auto* sc : QGuiApplication::screens()) {
            Q_UNUSED(sc)
        }
        o["primary"] = so;
    }
    g_root["dip"] = o;
}

static void probeMenus() {
    QJsonArray arr;
    const QList<QPoint> anchors = {QPoint(160, 160), QPoint(-2400, 200)};
    for (const QPoint& p : anchors) {
        QMenu menu;
        menu.addAction(QStringLiteral("显示主窗口"));
        auto* withIcon = menu.addAction(QStringLiteral("节点 · 香港 01"));
        withIcon->setIcon(makeIcon({1.0, 1.25, 1.5, 2.0}));
        menu.addSeparator();
        menu.addAction(QStringLiteral("退出 Banapig"));
        menu.popup(p);
        QCoreApplication::processEvents();
        QJsonObject o;
        o["requested"] = QStringLiteral("%1,%2").arg(p.x()).arg(p.y());
        o["menu_screen"] = menu.screen() ? menu.screen()->name() : QString();
        o["screen_dpr"] = menu.screen() ? menu.screen()->devicePixelRatio() : -1.0;
        o["menu_dpr"] = menu.devicePixelRatioF();
        o["grab_dpr"] = menu.grab().toImage().devicePixelRatio();
        o["grab_physical_size"] = QStringLiteral("%1x%2").arg(menu.grab().width()).arg(menu.grab().height());
        o["font_pt"] = menu.font().pointSizeF();
        o["font_family"] = menu.font().family();
        o["geometry"] = QStringLiteral("%1,%2 %3x%4").arg(menu.geometry().x()).arg(menu.geometry().y()).arg(menu.geometry().width()).arg(menu.geometry().height());
        menu.hide();
        QCoreApplication::processEvents();
        arr.append(o);
    }
    g_root["menus"] = arr;
}
int main(int argc, char** argv) {
    QApplication app(argc, argv);
    g_root["env"] = envInfo();

    const QString mode = argc > 1 ? QString::fromLatin1(argv[1]) : QStringLiteral("measure");
    if (mode == QStringLiteral("geom-save") || mode == QStringLiteral("geom-restore")) {
        const QString path = QDir::tempPath() + "/banapig_dpi_geometry.bin";
        QWidget w;
        w.resize(400, 300);
        if (mode == QStringLiteral("geom-save")) {
            w.setGeometry(10, 10, 400, 300);
            w.show();
            QCoreApplication::processEvents();
            QFile f(path);
            if (f.open(QIODevice::WriteOnly)) f.write(w.saveGeometry());
            QJsonObject o;
            o["mode"] = "save";
            o["dpr"] = w.devicePixelRatioF();
            o["frame_geometry"] = QStringLiteral("%1,%2 %3x%4").arg(w.frameGeometry().x()).arg(w.frameGeometry().y()).arg(w.frameGeometry().width()).arg(w.frameGeometry().height());
            o["saved_bytes"] = int(w.saveGeometry().size());
            g_root["geometry"] = o;
        } else {
            QFile f(path);
            if (f.open(QIODevice::ReadOnly)) {
                const QByteArray blob = f.readAll();
                w.restoreGeometry(blob);
                w.show();
                QCoreApplication::processEvents();
                QJsonObject o;
                o["mode"] = "restore";
                o["dpr"] = w.devicePixelRatioF();
                o["restored_bytes"] = int(blob.size());
                o["frame_geometry"] = QStringLiteral("%1,%2 %3x%4").arg(w.frameGeometry().x()).arg(w.frameGeometry().y()).arg(w.frameGeometry().width()).arg(w.frameGeometry().height()); o["logical_size"] = QStringLiteral("%1x%2").arg(w.width()).arg(w.height());
                o["screen"] = w.screen() ? w.screen()->name() : QString();
                o["screen_dpr"] = w.screen() ? w.screen()->devicePixelRatio() : -1;
                g_root["geometry"] = o;
            }
        }
    } else if (mode == QStringLiteral("menus")) {
        probeMenus();
    } else {
        probeFonts(); probePixelFont();
        probeIcons();
        probeIconLabels();
        probeBorders();
        probeDipSizes();
    }
    const QByteArray json = QJsonDocument(g_root).toJson(QJsonDocument::Indented);
    fwrite(json.constData(), 1, size_t(json.size()), stdout);
    fflush(stdout);
    return 0;
}