// SPDX-FileCopyrightText: 2026 minelogy-dev
// SPDX-License-Identifier: MIT

#include "frame.h"
#include "preferences.h"

#include <QAbstractButton>
#include <QApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QWindow>

#ifdef Q_OS_WIN
#include <windows.h>
#include <windowsx.h>
#include <dwmapi.h>
#endif

namespace {
enum class Action { Minimize, Maximize, Close };

class CaptionButton final : public QAbstractButton {
    Action action;
public:
    explicit CaptionButton(Action a) : action(a)
    {
        setFixedSize(46,36);
        setFocusPolicy(Qt::NoFocus);
        setObjectName(a == Action::Close ? "closeWindow" :
                      a == Action::Minimize ? "minimizeWindow" : "maximizeWindow");
    }
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        const bool hover = isEnabled() && (underMouse() || property("snapHover").toBool());
        const bool danger = action == Action::Close && (hover || isDown());
        if (isDown() || hover)
            p.fillRect(rect(),danger ? (isDown() ? QColor("#bb2132") : QColor("#d93043"))
                                     : QColor(isDown() ? Design::tone("#dce5ea","#405065")
                                                       : Design::tone("#edf2f5","#2c3d50")));
        QColor ink = danger ? QColor(Qt::white) : QColor(Design::tone("#344c61","#dce8f3"));
        if ((!window()->isActiveWindow() && !hover) || !isEnabled())
            ink = QColor(Design::tone("#758a9c","#8296aa"));
        p.setPen(QPen(ink,1));
        p.translate(width()/2,height()/2);
        switch (action) {
        case Action::Minimize:
            p.drawLine(-5,0,5,0);
            break;
        case Action::Maximize:
            if (window()->isMaximized()) {
                p.drawRect(-5,-3,8,8);
                p.drawPolyline(QPolygon{{-3,-4},{-3,-5},{5,-5},{5,3},{4,3}});
            } else p.drawRect(-5,-5,10,10);
            break;
        case Action::Close:
            p.setRenderHint(QPainter::Antialiasing);
            p.setPen(QPen(ink,1.25));
            p.drawLine(-5,-5,5,5);
            p.drawLine(-5,5,5,-5);
            break;
        }
    }
    void enterEvent(QEnterEvent *e) override { QAbstractButton::enterEvent(e); update(); }
    void leaveEvent(QEvent *e) override { QAbstractButton::leaveEvent(e); update(); }
};

class DragArea final : public QWidget {
    bool allowMaximize;
public:
    explicit DragArea(bool maximize = true) : allowMaximize(maximize)
    {
        setObjectName("titleBar");
        setFixedHeight(53);
    }
    void mousePressEvent(QMouseEvent *e) override
    {
        if (e->button() == Qt::LeftButton && window()->windowHandle()) {
            window()->windowHandle()->startSystemMove();
            e->accept();
        }
    }
    void mouseDoubleClickEvent(QMouseEvent *e) override
    {
        if (allowMaximize && e->button() == Qt::LeftButton) {
            if (window()->isMaximized()) window()->showNormal();
            else window()->showMaximized();
        }
    }
    void paintEvent(QPaintEvent *) override
    {
        QPainter(this).fillRect(rect(),palette().base());
    }
};

class DialogIcon final : public QWidget {
    Design::Icon glyph;
public:
    explicit DialogIcon(Design::Icon icon) : glyph(icon) { setFixedSize(22,22); }
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        Design::icon(glyph,Design::tone("#087f74","#64dfc5")).paint(&p,rect());
    }
};

#ifndef Q_OS_WIN
// Lightweight edge handles use Qt's native compositor protocol on Wayland.
class EdgeHandle final : public QWidget {
    Qt::Edges edges;
public:
    EdgeHandle(QWidget *parent, Qt::Edges sides, Qt::CursorShape shape)
        : QWidget(parent), edges(sides)
    {
        setCursor(shape);
        parent->installEventFilter(this);
    }
    bool eventFilter(QObject *watched, QEvent *e) override
    {
        if (watched == parentWidget() &&
            (e->type()==QEvent::Resize || e->type()==QEvent::Show || e->type()==QEvent::WindowStateChange)) {
            const auto *w = parentWidget();
            constexpr int grip = 5;
            bool side = edges.testFlag(Qt::LeftEdge) || edges.testFlag(Qt::RightEdge);
            bool end = edges.testFlag(Qt::TopEdge) || edges.testFlag(Qt::BottomEdge);
            setGeometry(edges.testFlag(Qt::RightEdge) ? w->width()-grip : 0,
                        edges.testFlag(Qt::BottomEdge) ? w->height()-grip : 0,
                        side ? grip : w->width(), end ? grip : w->height());
            setVisible(!w->isMaximized() && !w->isFullScreen());
            raise();
        }
        return false;
    }
    void mousePressEvent(QMouseEvent *e) override
    {
        if (e->button()==Qt::LeftButton && window()->windowHandle())
            window()->windowHandle()->startSystemResize(edges);
    }
};
void installGrips(QWidget *window)
{
    for (auto side : {Qt::LeftEdge,Qt::RightEdge})
        new EdgeHandle(window,side,Qt::SizeHorCursor);
    for (auto end : {Qt::TopEdge,Qt::BottomEdge})
        new EdgeHandle(window,end,Qt::SizeVerCursor);
    for (auto side : {Qt::LeftEdge,Qt::RightEdge})
        for (auto end : {Qt::TopEdge,Qt::BottomEdge})
            new EdgeHandle(window,side|end,(side==Qt::LeftEdge)==(end==Qt::TopEdge)
                           ? Qt::SizeFDiagCursor : Qt::SizeBDiagCursor);
}
#else
void setupWindowsFrame(QWidget *window, LONG_PTR buttons)
{
    if (QApplication::platformName() != "windows") return;
    const HWND h = reinterpret_cast<HWND>(window->winId());
    const auto style = GetWindowLongPtrW(h,GWL_STYLE);
    const auto frameStyle = style | WS_THICKFRAME | WS_SYSMENU | buttons;
    if (style != frameStyle) {
        SetWindowLongPtrW(h,GWL_STYLE,frameStyle);
        SetWindowPos(h,nullptr,0,0,0,0,SWP_NOACTIVATE|SWP_NOSIZE|SWP_NOMOVE|SWP_NOZORDER|SWP_FRAMECHANGED);
    }
    const MARGINS border{1,1,1,1};
    DwmExtendFrameIntoClientArea(h,&border);
}

QPoint clientPoint(QWidget *window, const MSG *msg)
{
    POINT point{GET_X_LPARAM(msg->lParam),GET_Y_LPARAM(msg->lParam)};
    ScreenToClient(msg->hwnd,&point);
    const qreal scale = window->devicePixelRatioF();
    return {int(point.x/scale),int(point.y/scale)};
}

int resizeHit(QWidget *window, const QPoint &pos)
{
    const bool left = pos.x() < 5, right = pos.x() >= window->width()-5;
    if (pos.y() < 5) return left ? HTTOPLEFT : right ? HTTOPRIGHT : HTTOP;
    if (pos.y() >= window->height()-5) return left ? HTBOTTOMLEFT : right ? HTBOTTOMRIGHT : HTBOTTOM;
    return left ? HTLEFT : right ? HTRIGHT : HTCLIENT;
}
#endif
}

DialogFrame::DialogFrame(QWidget *parent, const QString &title, Design::Icon glyph)
    : QDialog(parent,Qt::Dialog | Qt::FramelessWindowHint | Qt::WindowSystemMenuHint |
                     Qt::WindowCloseButtonHint)
{
    setWindowTitle(title);
    setProperty("customFrame",true);
    setAttribute(Qt::WA_StyledBackground);
    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(1,1,1,1);
    outer->setSpacing(0);
    bar = new DragArea(false);
    auto *header = new QHBoxLayout(bar);
    header->setContentsMargins(21,0,0,0);
    header->setSpacing(10);
    auto *image = new DialogIcon(glyph);
    auto *caption = Design::label(title,"h2");
    image->setAttribute(Qt::WA_TransparentForMouseEvents);
    caption->setAttribute(Qt::WA_TransparentForMouseEvents);
    header->addWidget(image);
    header->addWidget(caption,1);
    closeButton = new CaptionButton(Action::Close);
    closeButton->setFixedSize(52,bar->height());
    closeButton->setToolTip(Desk::tr("Close"));
    closeButton->setAccessibleName(closeButton->toolTip());
    header->addWidget(closeButton,0,Qt::AlignTop);
    connect(closeButton,&QAbstractButton::clicked,this,&QDialog::reject);
    outer->addWidget(bar);
    outer->addWidget(Design::line());
    contents = new QVBoxLayout;
    contents->setContentsMargins(21,17,21,18);
    outer->addLayout(contents,1);
#ifndef Q_OS_WIN
    installGrips(this);
#endif
}

WindowFrame::WindowFrame()
{
    setWindowFlags(Qt::Window | Qt::FramelessWindowHint | Qt::WindowSystemMenuHint |
                   Qt::WindowMinMaxButtonsHint | Qt::WindowCloseButtonHint);
#ifndef Q_OS_WIN
    installGrips(this);
#endif
}

QWidget *WindowFrame::titleBar(QWidget *brand, QWidget *caption)
{
    bar = new DragArea;
    auto *l = new QHBoxLayout(bar);
    l->setContentsMargins(0,0,0,0);
    l->setSpacing(0);
    for (auto *part : {brand,caption}) part->setAttribute(Qt::WA_TransparentForMouseEvents);
    l->addWidget(brand);
    l->addWidget(caption,1);
    minimizeButton = new CaptionButton(Action::Minimize);
    maximizeButton = new CaptionButton(Action::Maximize);
    closeButton = new CaptionButton(Action::Close);
    for (auto *control : {minimizeButton,maximizeButton,closeButton})
        l->addWidget(control,0,Qt::AlignTop);
    connect(minimizeButton,&QAbstractButton::clicked,this,&QWidget::showMinimized);
    connect(maximizeButton,&QAbstractButton::clicked,this,&WindowFrame::toggleMaximized);
    connect(closeButton,&QAbstractButton::clicked,this,&QWidget::close);
    refreshControls();
    return bar;
}

void WindowFrame::toggleMaximized()
{
    if (isMaximized()) showNormal();
    else showMaximized();
}

void WindowFrame::refreshControls()
{
    if (!bar || !maximizeButton) return;
    auto describe = [](QAbstractButton *b,const QString &text) {
        b->setToolTip(text);
        b->setAccessibleName(text);
        b->update();
    };
    describe(minimizeButton,Desk::tr("Minimize"));
    describe(maximizeButton,isMaximized() ? Desk::tr("Restore") : Desk::tr("Maximize"));
    describe(closeButton,Desk::tr("Close"));
}

void WindowFrame::changeEvent(QEvent *event)
{
    QMainWindow::changeEvent(event);
    if (event->type()==QEvent::WindowStateChange || event->type()==QEvent::ActivationChange ||
        event->type()==QEvent::LanguageChange)
        refreshControls();
}

#ifdef Q_OS_WIN
void DialogFrame::showEvent(QShowEvent *event)
{
    QDialog::showEvent(event);
    setupWindowsFrame(this,0);
}

bool DialogFrame::nativeEvent(const QByteArray &type, void *message, qintptr *result)
{
    if (type == "windows_generic_MSG") {
        const auto *msg = static_cast<MSG *>(message);
        if (msg->message == WM_NCCALCSIZE ||
            (msg->message == WM_NCLBUTTONDBLCLK && msg->wParam == HTCAPTION)) {
            *result = 0;
            return true;
        }
        if (msg->message == WM_NCHITTEST) {
            const auto pos = clientPoint(this,msg);
            *result = resizeHit(this,pos);
            const auto local = bar->mapFrom(this,pos);
            if (*result == HTCLIENT && bar->rect().contains(local) && bar->childAt(local) != closeButton)
                *result = HTCAPTION;
            return true;
        }
    }
    return QDialog::nativeEvent(type,message,result);
}

void WindowFrame::showEvent(QShowEvent *event)
{
    QMainWindow::showEvent(event);
    setupWindowsFrame(this,WS_MINIMIZEBOX | WS_MAXIMIZEBOX);
}

bool WindowFrame::nativeEvent(const QByteArray &type, void *message, qintptr *result)
{
    auto *msg = static_cast<MSG *>(message);
    if (type != "windows_generic_MSG" || !bar || !maximizeButton)
        return QMainWindow::nativeEvent(type,message,result);
    const auto h = msg->hwnd;
    auto handled = [result](qintptr value) { *result = value; return true; };
    switch (msg->message) {
    case WM_NCCALCSIZE: {
        // Let Qt paint to all four edges, including the caption area. When
        // zoomed, exclude the invisible resize border outside the work area.
        if (msg->wParam && IsZoomed(h) && !isFullScreen()) {
            auto *r = &reinterpret_cast<NCCALCSIZE_PARAMS *>(msg->lParam)->rgrc[0];
            MONITORINFO monitor{sizeof(MONITORINFO)};
            if (GetMonitorInfoW(MonitorFromRect(r,MONITOR_DEFAULTTONEAREST),&monitor)) {
                RECT clipped{};
                if (IntersectRect(&clipped,r,&monitor.rcWork)) *r = clipped;
            }
        }
        return handled(0);
    }
    case WM_NCHITTEST: {
        const QPoint pos = clientPoint(this,msg);
        if (!IsZoomed(h) && !isFullScreen()) {
            const int hit = resizeHit(this,pos);
            if (hit != HTCLIENT) return handled(hit);
        }
        if (bar->rect().contains(bar->mapFrom(this,pos))) {
            auto *control = bar->childAt(bar->mapFrom(this,pos));
            if (control==maximizeButton) return handled(HTMAXBUTTON);
            if (control==minimizeButton || control==closeButton) return handled(HTCLIENT);
            return handled(HTCAPTION);
        }
        return handled(HTCLIENT);
    }
    case WM_NCMOUSEMOVE:
    case WM_NCMOUSELEAVE: {
        const bool hover = msg->message == WM_NCMOUSEMOVE && msg->wParam==HTMAXBUTTON;
        if (hover != maximizeButton->property("snapHover").toBool()) {
            maximizeButton->setProperty("snapHover",hover);
            maximizeButton->update();
            if (hover) {
                TRACKMOUSEEVENT track{sizeof(TRACKMOUSEEVENT),TME_LEAVE|TME_NONCLIENT,h,0};
                TrackMouseEvent(&track);
            }
        }
        break;
    }
    case WM_NCLBUTTONDOWN:
    case WM_NCLBUTTONDBLCLK:
        if (msg->wParam==HTMAXBUTTON) {
            // Keep HTMAXBUTTON for Windows 11 Snap Layouts, then give Qt the
            // actual press so releasing outside the button cancels normally.
            POINT p{GET_X_LPARAM(msg->lParam),GET_Y_LPARAM(msg->lParam)};
            ScreenToClient(h,&p);
            SendMessageW(h,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(p.x,p.y));
            return handled(0);
        }
        if (msg->wParam==HTCAPTION && msg->message==WM_NCLBUTTONDBLCLK) {
            toggleMaximized();
            return handled(0);
        }
        break;
    default: break;
    }
    return QMainWindow::nativeEvent(type,message,result);
}
#endif
