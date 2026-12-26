// SPDX-FileCopyrightText: 2026 minelogy-dev
// SPDX-License-Identifier: MIT

#include "design.h"

#include <QApplication>
#include <QComboBox>
#include <QCompleter>
#include <QLineEdit>
#include <QSignalBlocker>
#include <QFontDatabase>
#include <QLabel>
#include <QHash>
#include <QPainter>
#include <QPainterPath>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QRegularExpressionValidator>
#include <QStyle>
#include <QScrollBar>
#include <QTimer>
#include <QTextBlock>
#include <QVBoxLayout>

static void initAssets() { Q_INIT_RESOURCE(assets); }

namespace Design {
namespace {
QPixmap render(Icon glyph, const QColor &color, int size)
{
    QPixmap pixmap(size, size);
    pixmap.fill(Qt::transparent);
    QPainter p(&pixmap);
    p.setRenderHint(QPainter::Antialiasing);
    p.scale(size / 24., size / 24.);
    p.setPen(QPen(color, 1.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    auto stroke = [&](QPolygonF points) { p.drawPolyline(points); };
    auto rect = [&](qreal x, qreal y, qreal w, qreal h, qreal r = 2.0) {
        p.drawRoundedRect(QRectF(x,y,w,h),r,r);
    };
    auto plus = [&]() { p.drawLine(12,5,12,19); p.drawLine(5,12,19,12); };
    switch (glyph) {
    case Logo:
        p.setBrush(QColor("#62e0c2"));
        p.setPen(Qt::NoPen);
        rect(0,0,24,24,6.2);
        p.setPen(QPen(QColor("#0e3040"),2.2,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
        stroke({{5.5,7},{10.5,12},{5.5,17}});
        p.drawLine(12,17,18,17);
        break;
    case Monitor:
        rect(2,4,20,13); p.drawLine(12,17,12,21); p.drawLine(7,21,17,21); break;
    case Terminal:
        rect(2,3,20,18); stroke({{6,8},{10,12},{6,16}}); p.drawLine(13,16,17,16); break;
    case Server:
        for (int y : {3,14}) {
            rect(2,y,20,7);
            p.drawPoint(QPointF(6,y+3.5));
            p.drawLine(QPointF(15,y+3.5), QPointF(18,y+3.5));
        } break;
    case File:
        stroke({{5,3},{14,3},{19,8},{19,21},{5,21},{5,3}});
        stroke({{14,3},{14,8},{19,8}}); p.drawLine(9,12,15,12); p.drawLine(9,16,14,16); break;
    case Folder:
    case AddFolder: {
        QPainterPath f;
        f.moveTo(4,5); f.lineTo(9,5); f.lineTo(11.5,7.5); f.lineTo(20,7.5);
        f.quadTo(22,7.5,22,9.5); f.lineTo(22,18); f.quadTo(22,20,20,20); f.lineTo(4,20);
        f.quadTo(2,20,2,18); f.lineTo(2,7); f.quadTo(2,5,4,5); f.closeSubpath();
        p.drawPath(f);
        if (glyph == AddFolder) { p.drawLine(12,11,12,17); p.drawLine(9,14,15,14); }
        break;
    }
    case Plus: plus(); break;
    case Refresh:
        p.drawArc(QRectF(4,4,16,16),48*16,270*16);
        stroke({{19,3},{19,7},{14,7}}); break;
    case Save:
        stroke({{4,3},{16,3},{21,8},{21,21},{3,21},{3,3},{4,3}});
        stroke({{8,21},{8,13},{16,13},{16,21}});
        stroke({{8,3},{8,8},{15,8},{15,3}}); break;
    case Code:
        stroke({{7,7},{2,12},{7,17}}); p.drawLine(14,4,10,20);
        stroke({{17,7},{22,12},{17,17}}); break;
    case Card:
        rect(2,3,20,8); rect(2,14,20,7); p.drawLine(6,7,8,7); p.drawLine(6,17,8,17); break;
    case Trash:
        p.drawLine(3,6,21,6); stroke({{6,6},{7,21},{17,21},{18,6}});
        stroke({{9,6},{9,3},{15,3},{15,6}}); p.drawLine(10,10,10,17); p.drawLine(14,10,14,17); break;
    case Copy: rect(8,8,12,13); stroke({{15,5},{15,3},{3,3},{3,16},{5,16}}); break;
    case Search: p.drawEllipse(QRectF(3,3,14,14)); p.drawLine(15,15,21,21); break;
    case Back: stroke({{15,6},{9,12},{15,18}}); break;
    case Up: stroke({{5,14},{12,7},{19,14}}); break;
    case Down: stroke({{5,10},{12,17},{19,10}}); break;
    case Sliders:
        for (int y : {5,12,19}) {
            const int x = y == 12 ? 15 : 9;
            p.drawLine(3,y,x-3,y); p.drawLine(x+3,y,21,y);
            p.drawEllipse(QPoint(x,y),2,2);
        }
        break;
    case Arrow: stroke({{9,6},{15,12},{9,18}}); break;
    case Menu: for (int x : {5,12,19}) p.drawEllipse(QPointF(x,12),0.8,0.8); break;
    case Close: p.drawLine(6,6,18,18); p.drawLine(18,6,6,18); break;
    case Check: stroke({{4,12},{9,17},{20,6}}); break;
    case Key:
        p.drawEllipse(QRectF(12,3,9,9)); stroke({{13,11},{3,21},{3,17}});
        p.drawLine(6,18,9,21); p.drawLine(9,15,11,17); break;
    case Link:
        p.save(); p.translate(12,12); p.rotate(45); rect(-4,-11,8,10,4); rect(-4,1,8,10,4);
        p.drawLine(0,-4,0,4); p.restore(); break;
    case Help: {
        p.drawEllipse(QRectF(2,2,20,20));
        QPainterPath hook;
        hook.moveTo(9.1,9);
        hook.cubicTo(9.4,5.2,15.2,5.2,15.2,8.9);
        hook.cubicTo(15.2,11.5,12,11,12,13.5);
        p.drawPath(hook);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(color));
        p.drawEllipse(QPointF(12,17),1.15,1.15);
        break;
    }
    case Info:
        p.drawEllipse(QRectF(3,3,18,18)); p.drawPoint(12,8); p.drawLine(12,12,12,16); break;
    case Sun:
        p.drawEllipse(QPointF(12,12),4.1,4.1);
        p.translate(12,12);
        for (int i = 0; i < 8; ++i) {
            p.drawLine(0,-8,0,-10);
            p.rotate(45.);
        }
        break;
    case Moon: {
        QPainterPath crescent;
        crescent.moveTo(10,3);
        crescent.cubicTo(-1,6,3,22,14,20.6);
        crescent.cubicTo(17,20.2,19.6,18,21,15);
        crescent.cubicTo(13.8,17.2,7,10,10,3);
        p.drawPath(crescent);
        break;
    }
    case Settings: {
        p.translate(12,12);
        p.drawEllipse(QPointF(),3.3,3.3);
        QPainterPath gear;
        for (int i = 0; i < 8; ++i) {
            QTransform turn;
            turn.rotate(i*45.);
            for (auto point : {QPointF(-2.6,-7.2),QPointF(-1.7,-9.7),
                               QPointF(1.7,-9.7),QPointF(2.6,-7.2)}) {
                if (gear.elementCount()) gear.lineTo(turn.map(point));
                else gear.moveTo(turn.map(point));
            }
        }
        gear.closeSubpath();
        p.drawPath(gear);
        break;
    }
    case Edit:
        stroke({{3,21},{4,16},{17,3},{21,7},{8,20},{3,21}}); p.drawLine(14,6,18,10); break;
    }
    return pixmap;
}
}

QIcon icon(Icon glyph, const QString &requested)
{
    const auto color = requested.isEmpty() ? QString(tone("#566679","#b4c8db")) : requested;
    static QHash<QString,QIcon> cache;
    const auto key = QString::number(glyph) + color;
    const auto cached = cache.constFind(key);
    if (cached != cache.cend()) return *cached;
    QIcon result;
    if (glyph == Logo) {
        for (int size : {16,29,32,48,58,96}) result.addPixmap(render(glyph,color,size));
    } else {
        // A toolbar glyph is used at 17-19 logical pixels.
        result.addPixmap(render(glyph,color,19));
        result.addPixmap(render(glyph,color,38));
    }
    cache.insert(key,result);
    return result;
}

QLabel *label(const QString &text, const QString &style)
{
    auto *l = new QLabel(text);
    l->setTextFormat(Qt::PlainText);
    l->setObjectName(style);
    return l;
}

class ActionButton final : public QPushButton {
    Icon glyph;
    void refreshIcon()
    {
        const auto style = objectName();
        const auto color = style == "primary" ? tone("#ffffff","#092925")
                         : style == "destructive" ? tone("#ffffff","#39121a")
                         : style.startsWith("rail") ? "#c8d9eb"
                         : style == "danger" ? tone("#bf4d50","#ff8894")
                         : style == "accent" || isChecked() ? tone("#007a70","#64dfc5")
                         : tone("#53677d","#afc2d5");
        setIcon(Design::icon(glyph == Down && isChecked() ? Up : glyph,color));
    }
    void changeEvent(QEvent *event) override
    {
        QPushButton::changeEvent(event);
        if (event->type() == QEvent::PaletteChange || event->type() == QEvent::StyleChange)
            refreshIcon();
    }
public:
    ActionButton(const QString &text, Icon symbol, const QString &style)
        : QPushButton(text), glyph(symbol)
    {
        setObjectName(style);
        refreshIcon();
        connect(this,&QPushButton::toggled,this,[this] { refreshIcon(); });
    }
};

QPushButton *button(const QString &text, Icon glyph, const QString &style, const QString &tip)
{
    auto *b = new ActionButton(text,glyph,style);
    b->setIconSize(QSize(17,17));
    b->setCursor(Qt::PointingHandCursor);
    b->setToolTip(tip);
    if (text.isEmpty()) b->setAccessibleName(tip);
    b->setAutoDefault(false);
    b->setMinimumHeight(36);
    return b;
}

QWidget *line(bool vertical)
{
    auto *w = new QWidget;
    w->setObjectName("line");
    if (vertical) w->setFixedWidth(1);
    else w->setFixedHeight(1);
    return w;
}

void install(QApplication &app)
{
    initAssets();
    app.setStyle("Fusion");
    app.setWindowIcon(icon(Logo));
    QFont font = app.font();
#ifdef Q_OS_WIN
    font.setFamilies({"Microsoft YaHei UI", "Segoe UI"});
    font.setStyleStrategy(QFont::PreferAntialias);
#elif defined(Q_OS_LINUX)
    font.setFamilies({"Noto Sans", "Noto Sans CJK SC", "WenQuanYi Micro Hei", "Sans Serif"});
#endif
    font.setPixelSize(14);
    app.setFont(font);
    installTheme(app);
}

void restrictDigits(QLineEdit *input, const QString &pattern)
{
    const auto *previous = input->validator();
    auto *validator = pattern.isEmpty() ? nullptr : new QRegularExpressionValidator(QRegularExpression(pattern),input);
    input->setValidator(validator);
    if (previous && previous->parent() == input) delete previous;
    input->setInputMethodHints(validator ? Qt::ImhDigitsOnly : Qt::ImhNone);
}

void markInvalid(QWidget *widget, bool invalid)
{
    if (widget->property("invalid").toBool() == invalid) return;
    widget->setProperty("invalid",invalid);
    widget->style()->unpolish(widget);
    widget->style()->polish(widget);
    widget->update();
}

class ChoiceBox final : public QComboBox {
protected:
    void paintEvent(QPaintEvent *event) override
    {
        QComboBox::paintEvent(event);
        if (count() == 0) return;
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.translate(width()-16, height()/2);
        p.setPen(QPen(QColor(tone("#61768a","#a5b7c9")),1.6,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
        p.drawPolyline(QPolygonF{{-4,-2},{0,2},{4,-2}});
    }
};

QComboBox *choice() { return new ChoiceBox; }

QComboBox *editableChoice(const QString &id)
{
    auto *box = choice();
    box->setObjectName(id);
    box->setEditable(true);
    box->setInsertPolicy(QComboBox::NoInsert);
    box->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    box->setMinimumContentsLength(8);
    box->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);
    box->setMaxVisibleItems(10);
    box->lineEdit()->setClearButtonEnabled(true);
    box->completer()->setCompletionMode(QCompleter::PopupCompletion);
    box->completer()->setCaseSensitivity(Qt::CaseInsensitive);
    box->completer()->setFilterMode(Qt::MatchContains);
    return box;
}

void setChoices(QComboBox *box, const QStringList &items)
{
    const auto text = box->currentText();
    auto *edit = box->lineEdit();
    const int cursor = edit->cursorPosition(), start = edit->selectionStart();
    const int length = int(edit->selectedText().size());
    const QSignalBlocker block(box), blockEdit(edit);
    box->clear();
    box->addItems(items);
    box->setCurrentIndex(-1);
    box->setEditText(text);
    if (start >= 0) edit->setSelection(start,length);
    else edit->setCursorPosition(cursor);
}

class SourceEdit : public QPlainTextEdit {
    class Gutter : public QWidget {
        SourceEdit *editor;
    public:
        explicit Gutter(SourceEdit *e) : QWidget(e), editor(e) {}
        void paintEvent(QPaintEvent *) override { editor->drawGutter(this); }
    };
    Gutter *gutter;
    bool showNumbers = true;
    bool pending = false;
    void scheduleHighlight()
    {
        if (!isVisible() || pending) return;
        pending = true;
        QTimer::singleShot(0,this,[this] {
            pending = false;
            if (isVisible()) highlightViewport();
        });
    }
    // SSH directives are line oriented. Keep formatting only for the visible
    // blocks instead of allocating a text layout for each line in the file.
    void highlightViewport()
    {
        QList<QTextEdit::ExtraSelection> spans;
        QTextEdit::ExtraSelection active;
        active.cursor = textCursor();
        active.cursor.clearSelection();
        active.format.setBackground(QColor(tone("#f0f8f7","#203742")));
        active.format.setProperty(QTextFormat::FullWidthSelection,true);
        spans.append(active);
        static const QRegularExpression first(R"(^\s*([A-Za-z][A-Za-z0-9]*))");
        for (auto block = firstVisibleBlock(); block.isValid(); block = block.next()) {
            if (blockBoundingGeometry(block).translated(contentOffset()).top() > viewport()->height()) break;
            const auto text = block.text();
            auto color = [&](int start, int end, const QColor &ink) {
                QTextEdit::ExtraSelection span;
                span.cursor = QTextCursor(block);
                span.cursor.setPosition(block.position()+start);
                span.cursor.setPosition(block.position()+end,QTextCursor::KeepAnchor);
                span.format.setForeground(ink);
                spans.append(span);
            };
            const auto match = first.match(text);
            if (match.hasMatch()) {
                const auto word = match.captured(1).toLower();
                color(int(match.capturedStart(1)),int(match.capturedEnd(1)),
                      QColor(word=="host" || word=="match" ? tone("#7048ae","#c7afff") : tone("#06786d","#60e2cb")));
            }
            QChar quote;
            for (int i = 0; i < text.size(); ++i) {
                if (text[i] == '\\') { ++i; continue; }
                if (quote.isNull()) {
                    if (text[i] == '#') {color(i,int(text.size()),QColor(tone("#798d9f","#96aabd"))); break;}
                    if (text[i] == '"' || text[i] == '\'') quote = text[i];
                } else if (text[i] == quote) quote = {};
            }
        }
        setExtraSelections(spans);
        gutter->update();
    }
    int widthForNumbers() const { return 30 + fontMetrics().horizontalAdvance('0') * qMax(2, int(QString::number(blockCount()).size())); }
    void alignNumbers()
    {
        const int w = showNumbers ? widthForNumbers() : 0;
        setViewportMargins(w, 0, 0, 0);
        gutter->setGeometry(0,0,w,height());
    }
    void drawGutter(QWidget *g)
    {
        QPainter p(g);
        p.fillRect(g->rect(), QColor(tone("#f7f9fc","#141f2c")));
        p.setFont(font());
        for (auto block = firstVisibleBlock(); block.isValid(); block = block.next()) {
            int top = qRound(blockBoundingGeometry(block).translated(contentOffset()).top());
            if (top > g->height()) break;
            p.setPen(QColor(block == textCursor().block() ? tone("#087e72","#64dfc5") : tone("#91a1b2","#8194ac")));
            p.drawText(0,top,g->width()-12,fontMetrics().height(),Qt::AlignRight,QString::number(block.blockNumber()+1));
        }
    }
    void changeEvent(QEvent *event) override
    {
        QPlainTextEdit::changeEvent(event);
        if (event->type() == QEvent::PaletteChange || event->type() == QEvent::StyleChange)
            scheduleHighlight();
    }
    void showEvent(QShowEvent *event) override { QPlainTextEdit::showEvent(event); scheduleHighlight(); }
    void resizeEvent(QResizeEvent *event) override { QPlainTextEdit::resizeEvent(event); alignNumbers(); scheduleHighlight(); }
public:
    void configure(int pixels, bool numbers)
    {
        QFont fixed = font();
        fixed.setPixelSize(pixels);
        setFont(fixed);
        setTabStopDistance(4.0 * fontMetrics().horizontalAdvance(' '));
        showNumbers = numbers;
        gutter->setVisible(numbers);
        alignNumbers();
        scheduleHighlight();
    }
    SourceEdit() : gutter(new Gutter(this))
    {
        setObjectName("sourceEdit");
        gutter->setObjectName("sourceGutter");
        auto fixed = QFontDatabase::systemFont(QFontDatabase::FixedFont);
#ifdef Q_OS_WIN
        fixed.setFamilies({"Consolas", "Microsoft YaHei UI"});
#endif
        setFont(fixed);
        document()->setDocumentMargin(12);
        setLineWrapMode(NoWrap);
        setPlaceholderText("Host dev\n    HostName example.org");
        connect(verticalScrollBar(),&QScrollBar::valueChanged,this,&SourceEdit::scheduleHighlight);
        connect(this,&QPlainTextEdit::textChanged,this,&SourceEdit::scheduleHighlight);
        connect(this,&QPlainTextEdit::updateRequest,this,[this] {gutter->update();});
        connect(this,&QPlainTextEdit::blockCountChanged,this,[this] {alignNumbers();});
        connect(this,&QPlainTextEdit::cursorPositionChanged,this,&SourceEdit::scheduleHighlight);
    }
};

Source::Source() : edit(new SourceEdit)
{
    setAttribute(Qt::WA_StyledBackground);
    setObjectName("panel");
    auto *l = new QVBoxLayout(this);
    l->setContentsMargins(1,8,1,8);
    l->addWidget(edit);
}
QPlainTextEdit *Source::editor() const { return edit; }
void Source::configure(int fontSize, bool lineNumbers) { edit->configure(fontSize,lineNumbers); }
}
