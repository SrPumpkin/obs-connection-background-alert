// SPDX-FileCopyrightText: 2026 SrPumpkin
// SPDX-License-Identifier: GPL-2.0-or-later

#include "BackgroundColorController.hpp"

#include "Logging.hpp"

#include <QApplication>
#include <QBrush>
#include <QEvent>
#include <QMainWindow>
#include <QMetaObject>
#include <QRegularExpression>
#include <QThread>

#include <algorithm>
#include <cmath>
#include <vector>

namespace ocba {
namespace {
constexpr int kBinarySearchSteps = 22;

QColor parseStyleColor(const QString &token)
{
  if (token.startsWith(QLatin1Char('#'))) {
    return QColor(token);
  }

  static const QRegularExpression functionPattern(
    QStringLiteral(
      R"(^rgba?\s*\(\s*(\d{1,3})\s*,\s*(\d{1,3})\s*,\s*(\d{1,3})(?:\s*,\s*(\d+(?:\.\d+)?))?\s*\)$)"),
    QRegularExpression::CaseInsensitiveOption);
  const QRegularExpressionMatch match = functionPattern.match(token);
  if (!match.hasMatch()) {
    return {};
  }

  const int red = std::clamp(match.captured(1).toInt(), 0, 255);
  const int green = std::clamp(match.captured(2).toInt(), 0, 255);
  const int blue = std::clamp(match.captured(3).toInt(), 0, 255);
  int alpha = 255;
  if (!match.captured(4).isEmpty()) {
    const double parsed = match.captured(4).toDouble();
    alpha = parsed <= 1.0
              ? static_cast<int>(std::lround(std::clamp(parsed, 0.0, 1.0) * 255.0))
              : std::clamp(static_cast<int>(std::lround(parsed)), 0, 255);
  }
  return QColor(red, green, blue, alpha);
}

QString formatStyleColor(const QString &originalToken, const QColor &color)
{
  if (originalToken.startsWith(QLatin1Char('#'))) {
    const bool hasAlpha = originalToken.size() == 5 || originalToken.size() == 9;
    return color.name(hasAlpha ? QColor::HexArgb : QColor::HexRgb);
  }

  if (originalToken.startsWith(QStringLiteral("rgba"), Qt::CaseInsensitive)) {
    return QStringLiteral("rgba(%1, %2, %3, %4)")
      .arg(color.red())
      .arg(color.green())
      .arg(color.blue())
      .arg(QString::number(color.alphaF(), 'f', 3));
  }

  return QStringLiteral("rgb(%1, %2, %3)").arg(color.red()).arg(color.green()).arg(color.blue());
}

std::vector<bool> styleValueMask(const QString &source)
{
  std::vector<bool> allowed(static_cast<std::size_t>(source.size()), false);
  int braceDepth = 0;
  bool inValue = false;
  bool inComment = false;
  QChar quote;
  bool escaped = false;

  for (qsizetype index = 0; index < source.size(); ++index) {
    const QChar current = source.at(index);
    const QChar next = index + 1 < source.size() ? source.at(index + 1) : QChar{};

    if (inComment) {
      if (current == QLatin1Char('*') && next == QLatin1Char('/')) {
        inComment = false;
        ++index;
      }
      continue;
    }

    if (!quote.isNull()) {
      if (escaped) {
        escaped = false;
      } else if (current == QLatin1Char('\\')) {
        escaped = true;
      } else if (current == quote) {
        quote = {};
      }
      continue;
    }

    if (current == QLatin1Char('/') && next == QLatin1Char('*')) {
      inComment = true;
      ++index;
      continue;
    }
    if (current == QLatin1Char('\'') || current == QLatin1Char('"')) {
      quote = current;
      continue;
    }
    if (current == QLatin1Char('{')) {
      ++braceDepth;
      inValue = false;
      continue;
    }
    if (current == QLatin1Char('}')) {
      braceDepth = std::max(0, braceDepth - 1);
      inValue = false;
      continue;
    }
    if (braceDepth <= 0) {
      continue;
    }
    if (!inValue && current == QLatin1Char(':')) {
      inValue = true;
      continue;
    }
    if (inValue && current == QLatin1Char(';')) {
      inValue = false;
      continue;
    }
    if (inValue) {
      allowed[static_cast<std::size_t>(index)] = true;
    }
  }

  return allowed;
}
} // namespace

BackgroundColorController::BackgroundColorController(QMainWindow *mainWindow, QObject *parent)
  : QObject(parent), mainWindow_(mainWindow)
{
}

BackgroundColorController::~BackgroundColorController()
{
  restore();
}

bool BackgroundColorController::applyAlert(const QColor &targetColor)
{
  if (QThread::currentThread() != thread()) {
    bool result = false;
    const bool invoked = QMetaObject::invokeMethod(
      this, [this, targetColor, &result]() { result = applyAlert(targetColor); },
      Qt::BlockingQueuedConnection);
    return invoked && result;
  }

  if (!targetColor.isValid() || qApp == nullptr || mainWindow_ == nullptr) {
    OCBA_LOG(LOG_WARNING, "Cannot tint the OBS interface: target color or frontend is unavailable");
    return false;
  }

  if (!baseCaptured_) {
    captureBaseTheme();
  }

  activeColor_ = targetColor;
  applyCurrentTint();
  applied_ = true;
  return true;
}

void BackgroundColorController::restore()
{
  if (QThread::currentThread() != thread()) {
    (void)QMetaObject::invokeMethod(this, [this]() { restore(); }, Qt::BlockingQueuedConnection);
    return;
  }

  refreshPending_ = false;
  if (!baseCaptured_ || qApp == nullptr) {
    applied_ = false;
    return;
  }

  changingTheme_ = true;
  qApp->setStyleSheet(baseApplicationStyleSheet_);
  qApp->setPalette(baseApplicationPalette_);
  restoreCapturedWidgetPalettes(false);
  changingTheme_ = false;

  qApp->removeEventFilter(this);
  widgetSnapshots_.clear();
  activeColor_ = {};
  appliedApplicationPalette_ = {};
  appliedApplicationStyleSheet_.clear();
  baseCaptured_ = false;
  applied_ = false;
}

void BackgroundColorController::refreshTheme()
{
  if (QThread::currentThread() != thread()) {
    (void)QMetaObject::invokeMethod(this, [this]() { refreshTheme(); }, Qt::QueuedConnection);
    return;
  }
  scheduleThemeRefresh();
}

bool BackgroundColorController::isApplied() const noexcept
{
  return applied_;
}

bool BackgroundColorController::eventFilter(QObject *watched, QEvent *event)
{
  if (!baseCaptured_ || changingTheme_) {
    return QObject::eventFilter(watched, event);
  }

  if (watched == qApp && event->type() == QEvent::ApplicationPaletteChange) {
    scheduleThemeRefresh();
  } else if (watched == mainWindow_ && event->type() == QEvent::StyleChange) {
    scheduleThemeRefresh();
  }

  if (auto *widget = qobject_cast<QWidget *>(watched); widget != nullptr) {
    if (event->type() == QEvent::Polish || event->type() == QEvent::Show) {
      // Only widgets with their own explicit palette need a snapshot. Widgets
      // that inherit the application palette follow the application tint without
      // being converted into permanently explicit palettes.
      captureWidget(widget);
    } else if (event->type() == QEvent::PaletteChange && applied_ &&
               widget->testAttribute(Qt::WA_SetPalette)) {
      // Preserve a palette explicitly changed by OBS or another plugin while
      // our tint is active, then immediately tint that new base palette.
      const auto snapshot = std::find_if(widgetSnapshots_.begin(), widgetSnapshots_.end(),
                                         [widget](const WidgetSnapshot &candidate) {
                                           return candidate.widget.data() == widget;
                                         });
      if (snapshot == widgetSnapshots_.end()) {
        captureWidget(widget);
      } else if (!snapshot->hasAppliedPalette || widget->palette() != snapshot->appliedPalette) {
        snapshot->basePalette = widget->palette();
        snapshot->appliedPalette = tintPalette(snapshot->basePalette, activeColor_);
        snapshot->hasAppliedPalette = true;
        changingTheme_ = true;
        widget->setPalette(snapshot->appliedPalette);
        changingTheme_ = false;
      }
    }
  }

  return QObject::eventFilter(watched, event);
}

void BackgroundColorController::captureBaseTheme()
{
  baseApplicationPalette_ = qApp->palette();
  baseApplicationStyleSheet_ = qApp->styleSheet();
  captureExistingWidgets();
  qApp->installEventFilter(this);
  baseCaptured_ = true;
}

void BackgroundColorController::captureExistingWidgets()
{
  const auto widgets = QApplication::allWidgets();
  widgetSnapshots_.reserve(static_cast<std::size_t>(widgets.size()));
  for (QWidget *widget : widgets) {
    captureWidget(widget);
  }
}

void BackgroundColorController::captureWidget(QWidget *widget)
{
  if (widget == nullptr || !widget->testAttribute(Qt::WA_SetPalette)) {
    return;
  }
  const auto existing = std::find_if(widgetSnapshots_.cbegin(), widgetSnapshots_.cend(),
                                     [widget](const WidgetSnapshot &snapshot) {
                                       return snapshot.widget.data() == widget;
                                     });
  if (existing != widgetSnapshots_.cend()) {
    return;
  }
  widgetSnapshots_.push_back({widget, widget->palette(), {}, false});
  if (applied_ && !changingTheme_ && activeColor_.isValid()) {
    WidgetSnapshot &snapshot = widgetSnapshots_.back();
    snapshot.appliedPalette = tintPalette(snapshot.basePalette, activeColor_);
    snapshot.hasAppliedPalette = true;
    changingTheme_ = true;
    widget->setPalette(snapshot.appliedPalette);
    changingTheme_ = false;
  }
}

void BackgroundColorController::applyCurrentTint()
{
  changingTheme_ = true;
  appliedApplicationPalette_ = tintPalette(baseApplicationPalette_, activeColor_);
  appliedApplicationStyleSheet_ = tintStyleSheet(baseApplicationStyleSheet_, activeColor_);
  qApp->setPalette(appliedApplicationPalette_);
  qApp->setStyleSheet(appliedApplicationStyleSheet_);
  applyToCapturedWidgets();
  changingTheme_ = false;
}

void BackgroundColorController::applyToCapturedWidgets()
{
  for (auto &snapshot : widgetSnapshots_) {
    QWidget *widget = snapshot.widget.data();
    if (widget != nullptr) {
      snapshot.appliedPalette = tintPalette(snapshot.basePalette, activeColor_);
      snapshot.hasAppliedPalette = true;
      widget->setPalette(snapshot.appliedPalette);
    }
  }
}

void BackgroundColorController::scheduleThemeRefresh()
{
  if (refreshPending_ || !applied_) {
    return;
  }
  refreshPending_ = true;
  (void)QMetaObject::invokeMethod(
    this,
    [this]() {
      refreshPending_ = false;
      refreshBaseTheme();
    },
    Qt::QueuedConnection);
}

void BackgroundColorController::refreshBaseTheme()
{
  if (!baseCaptured_ || !applied_ || qApp == nullptr || !activeColor_.isValid()) {
    return;
  }

  changingTheme_ = true;

  // A theme update may change only the palette, only the style sheet, or both.
  // Keep the old base for a component that is still exactly our applied tint;
  // otherwise adopt the externally supplied value as the new base.
  const QPalette currentPalette = qApp->palette();
  const QString currentStyleSheet = qApp->styleSheet();
  const QPalette nextBasePalette =
    currentPalette == appliedApplicationPalette_ ? baseApplicationPalette_ : currentPalette;
  const QString nextBaseStyleSheet = currentStyleSheet == appliedApplicationStyleSheet_
                                       ? baseApplicationStyleSheet_
                                       : currentStyleSheet;

  // Strip only palettes that are still exactly the values applied by this
  // plugin. A palette changed by OBS or another plugin is preserved.
  restoreCapturedWidgetPalettes(true);
  widgetSnapshots_.clear();
  baseApplicationPalette_ = nextBasePalette;
  baseApplicationStyleSheet_ = nextBaseStyleSheet;
  captureExistingWidgets();

  appliedApplicationPalette_ = tintPalette(baseApplicationPalette_, activeColor_);
  appliedApplicationStyleSheet_ = tintStyleSheet(baseApplicationStyleSheet_, activeColor_);
  qApp->setPalette(appliedApplicationPalette_);
  qApp->setStyleSheet(appliedApplicationStyleSheet_);
  applyToCapturedWidgets();
  changingTheme_ = false;
}

void BackgroundColorController::restoreCapturedWidgetPalettes(const bool preserveExternalChanges)
{
  for (auto &snapshot : widgetSnapshots_) {
    QWidget *widget = snapshot.widget.data();
    if (widget == nullptr) {
      continue;
    }
    if (preserveExternalChanges && snapshot.hasAppliedPalette &&
        widget->palette() != snapshot.appliedPalette) {
      continue;
    }
    widget->setPalette(snapshot.basePalette);
  }
}

QPalette BackgroundColorController::tintPalette(const QPalette &source, const QColor &target)
{
  QPalette result(source);
  constexpr QPalette::ColorGroup groups[] = {
    QPalette::Active,
    QPalette::Disabled,
    QPalette::Inactive,
  };

  for (const QPalette::ColorGroup group : groups) {
    for (int roleValue = 0; roleValue < static_cast<int>(QPalette::NColorRoles); ++roleValue) {
      const auto role = static_cast<QPalette::ColorRole>(roleValue);
      if (role == QPalette::NoRole) {
        continue;
      }

      QBrush brush = source.brush(group, role);
      if (brush.style() == Qt::NoBrush) {
        continue;
      }
      brush.setColor(tintColor(brush.color(), target));
      result.setBrush(group, role, brush);
    }
  }
  return result;
}

QColor BackgroundColorController::tintColor(const QColor &source, const QColor &target)
{
  if (!source.isValid() || !target.isValid()) {
    return source;
  }

  const QColor targetHsl = target.toHsl();
  const float hue = targetHsl.hslHueF();
  const float saturation = std::clamp(targetHsl.hslSaturationF(), 0.0F, 1.0F);
  const double wantedLuminance = relativeLuminance(source);

  float low = 0.0F;
  float high = 1.0F;
  QColor candidate;
  for (int step = 0; step < kBinarySearchSteps; ++step) {
    const float lightness = (low + high) * 0.5F;
    if (hue < 0.0F) {
      candidate = QColor::fromHslF(0.0F, 0.0F, lightness, source.alphaF());
    } else {
      candidate = QColor::fromHslF(hue, saturation, lightness, source.alphaF());
    }
    if (relativeLuminance(candidate) < wantedLuminance) {
      low = lightness;
    } else {
      high = lightness;
    }
  }

  const float lightness = (low + high) * 0.5F;
  return hue < 0.0F ? QColor::fromHslF(0.0F, 0.0F, lightness, source.alphaF())
                   : QColor::fromHslF(hue, saturation, lightness, source.alphaF());
}

QString BackgroundColorController::tintStyleSheet(const QString &source, const QColor &target)
{
  if (source.isEmpty()) {
    return source;
  }

  static const QRegularExpression colorPattern(
    QStringLiteral(
      R"((#[0-9A-Fa-f]{8}|#[0-9A-Fa-f]{6}|#[0-9A-Fa-f]{4}|#[0-9A-Fa-f]{3}|rgba?\s*\(\s*\d{1,3}\s*,\s*\d{1,3}\s*,\s*\d{1,3}(?:\s*,\s*\d+(?:\.\d+)?)?\s*\)))"),
    QRegularExpression::CaseInsensitiveOption);

  const std::vector<bool> allowed = styleValueMask(source);
  QString result;
  result.reserve(source.size());
  qsizetype cursor = 0;
  QRegularExpressionMatchIterator iterator = colorPattern.globalMatch(source);
  while (iterator.hasNext()) {
    const QRegularExpressionMatch match = iterator.next();
    const qsizetype start = match.capturedStart(1);
    if (start < 0 || static_cast<std::size_t>(start) >= allowed.size() ||
        !allowed[static_cast<std::size_t>(start)]) {
      continue;
    }

    result.append(source.mid(cursor, start - cursor));
    const QString token = match.captured(1);
    const QColor parsed = parseStyleColor(token);
    result.append(parsed.isValid() ? formatStyleColor(token, tintColor(parsed, target)) : token);
    cursor = match.capturedEnd(1);
  }
  result.append(source.mid(cursor));
  return result;
}

double BackgroundColorController::relativeLuminance(const QColor &color)
{
  const auto linear = [](const double component) {
    return component <= 0.04045 ? component / 12.92
                                : std::pow((component + 0.055) / 1.055, 2.4);
  };
  return 0.2126 * linear(color.redF()) + 0.7152 * linear(color.greenF()) +
         0.0722 * linear(color.blueF());
}

} // namespace ocba
