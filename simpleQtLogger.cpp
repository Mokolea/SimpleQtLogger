/*
  Simple Logger for Qt

  Mario Ban, 2015-05
  https://github.com/Mokolea/SimpleQtLogger

  GNU Lesser General Public License v2.1
  Copyright (C) 2023 Mario Ban
*/

#include "simpleQtLogger.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QFileInfo>
#include <QtDebug>
#if (QT_VERSION >= QT_VERSION_CHECK(5, 4, 0))
#include <QElapsedTimer>
#endif
#if (QT_VERSION >= QT_VERSION_CHECK(5, 0, 0))
#include <QThreadStorage>
#include <cstdio>
#endif

namespace simpleqtlogger
{

#if (QT_VERSION >= QT_VERSION_CHECK(5, 0, 0))
// Qt messages sent by SimpleQtLogger itself (qDebug sink, log-file state and errors) bypass the installed
// message handler, so they don't loop back into the sinks (counter per thread, nesting allowed)
struct MessageHandlerBypassCount {
  int count;
  MessageHandlerBypassCount() : count(0) {} // non-trivial type for QThreadStorage (no C++11 thread_local)
};
static QThreadStorage<MessageHandlerBypassCount> messageHandlerBypassCount;

class MessageHandlerBypass
{
  public:
    MessageHandlerBypass()
    {
      ++messageHandlerBypassCount.localData().count;
    }
    ~MessageHandlerBypass()
    {
      --messageHandlerBypassCount.localData().count;
    }
    static bool active()
    {
      return messageHandlerBypassCount.hasLocalData() && messageHandlerBypassCount.localData().count > 0;
    }
};
#define SQTL_MESSAGE_HANDLER_BYPASS   MessageHandlerBypass _sqtl_bypass_
#else
#define SQTL_MESSAGE_HANDLER_BYPASS   /* nop */
#endif

/* Log-sinks */
bool ENABLE_LOG_SINK_FILE = true;
bool ENABLE_LOG_SINK_CONSOLE = false;
bool ENABLE_LOG_SINK_QDEBUG = false;
bool ENABLE_LOG_SINK_SIGNAL = false;
bool ENABLE_LOG_SINK_SYSLOG = false;

#ifdef SQTL_SYSLOG_AVAILABLE
QString NAME_LOG_SINK_SYSLOG = "";
int FACILITY_LOG_SINK_SYSLOG = LOG_USER;
#endif

/* Log-level */
EnableLogLevels::EnableLogLevels()
  : logLevel_FATAL(true)
  , logLevel_ERROR(true)
  , logLevel_WARNING(true)
  , logLevel_NOTE(true)
  , logLevel_INFO(true)
  , logLevel_DEBUG(false)
  , logLevel_FUNCTION(false)
  , logLevel_INTERNAL(true)
{}
bool EnableLogLevels::enabled(LogLevel logLevel) const
{
  if (logLevel == LogLevel_FATAL) {
    return logLevel_FATAL;
  }
  if (logLevel == LogLevel_ERROR) {
    return logLevel_ERROR;
  }
  if (logLevel == LogLevel_WARNING) {
    return logLevel_WARNING;
  }
  if (logLevel == LogLevel_NOTE) {
    return logLevel_NOTE;
  }
  if (logLevel == LogLevel_INFO) {
    return logLevel_INFO;
  }
  if (logLevel == LogLevel_DEBUG) {
    return logLevel_DEBUG;
  }
  if (logLevel == LogLevel_FUNCTION) {
    return logLevel_FUNCTION;
  }
  if (logLevel == LogLevel_INTERNAL) {
    return logLevel_INTERNAL;
  }
  return false;
}
EnableLogLevels ENABLE_LOG_LEVELS;

/* Log-function stack-trace */
bool ENABLE_FUNCTION_STACK_TRACE = true;

/* Sink console color */
bool ENABLE_CONSOLE_COLOR = true;
/* Sink console trimmed messages */
bool ENABLE_CONSOLE_TRIMMED = true;

/* Console */
bool ENABLE_CONSOLE_LOG_FILE_STATE = true;

// -------------------------------------------------------------------------------------------------

Sink::Sink(QObject* parent)
  : QObject(parent)
  , _logFormat(DEFAULT_LOG_FORMAT)
  , _logFormatInt(DEFAULT_LOG_FORMAT_INTERNAL)
{
  // qDebug("Sink::Sink");
}

Sink::~Sink()
{
  // qDebug("Sink::~Sink");
}

void Sink::setLogFormat(const QString& logFormat, const QString& logFormatInt)
{
  // qDebug("Sink::setLogFormat");
  _logFormat = logFormat;
  _logFormatInt = logFormatInt;
}

void Sink::setLogLevels(const EnableLogLevels& enableLogLevels)
{
  // qDebug("Sink::setLogLevels");
  _enableLogLevels = enableLogLevels;
}

EnableLogLevels Sink::getLogLevels() const
{
  // qDebug("Sink::getLogLevels");
  return _enableLogLevels;
}

#if (QT_VERSION >= QT_VERSION_CHECK(5, 0, 0))
bool Sink::addLogFilter(const QRegularExpression& re)
{
  // qDebug("Sink::addLogFilter");
  if (!re.isValid()) {
    return false;
  }
  _reList.append(re);
  return true;
}
#endif

QString Sink::formatMessage(const QString& ts, const QString& tid, const QString& text, LogLevel logLevel, const QString& functionName, const QString& fileName, unsigned int lineNumber, bool trimmed, const QString& logFormatSuffix) const
{
  // qDebug("Sink::formatMessage");

  QString textOut;
  if (text.isEmpty()) {
    textOut = (logLevel == LogLevel_FUNCTION) ? "-" : "?";
  }
  else if (trimmed || logLevel == LogLevel_INTERNAL) {
    textOut = text.trimmed();
  }
  else {
    textOut = text;
  }

  QString message(_logFormatInt);
  if (logLevel != LogLevel_INTERNAL) {
    message = _logFormat;
    message.append(logFormatSuffix); // no operator+, it may be a QStringBuilder (QT_USE_QSTRINGBUILDER)
  }
  message.replace("<TS>", ts).replace("<TID>", tid).replace("<LL>", QString(LOG_LEVEL_CHAR[logLevel]));
  if (logLevel != LogLevel_INTERNAL) { // internal format: following TAGs are not processed: <FUNC>, <FILE>, <LINE>
    message.replace("<FUNC>", functionName).replace("<FILE>", fileName).replace("<LINE>", QString("%1").arg(lineNumber));
  }
  return message.replace("<TEXT>", textOut); // last, so TAGs in the log-message are not expanded
}

bool Sink::checkLogLevelsEnabled(LogLevel logLevel) const
{
  // qDebug("Sink::checkLogLevelsEnabled");
  return _enableLogLevels.enabled(logLevel);
}

bool Sink::checkFilter(const QString& text) const
{
  // qDebug("Sink::checkFilter");
#if (QT_VERSION >= QT_VERSION_CHECK(5, 0, 0))
  if (_reList.isEmpty()) {
    return true;
  }

  // C++11: for(const QRegularExpression& re : _reList) {...}
  for (int i = 0; i < _reList.size(); ++i) {
    QRegularExpressionMatch match = _reList[i].match(text, 0);
    if (match.hasMatch()) {
      return true;
    }
  }
  return false;
#else
  Q_UNUSED(text);
  return true;
#endif
}

// -------------------------------------------------------------------------------------------------

SinkConsoleLog::SinkConsoleLog(QObject* parent)
  : Sink(parent)
{
  // qDebug("SinkConsoleLog::SinkConsoleLog");
}

SinkConsoleLog::~SinkConsoleLog()
{
  // qDebug("SinkConsoleLog::~SinkConsoleLog");
}

void SinkConsoleLog::slotLog(const QString& ts, const QString& tid, const QString& text, LogLevel logLevel, const QString& functionName, const QString& fileName, unsigned int lineNumber)
{
  // qDebug("SinkConsoleLog::slotLog");

  if (!ENABLE_LOG_SINK_CONSOLE) {
    return;
  }
  if (!checkLogLevelsEnabled(logLevel)) {
    return;
  }
  if (logLevel != LogLevel_INTERNAL && !checkFilter(text)) {
    return;
  }

  QTextStream out(stdout);
  // out.setCodec("UTF-8");
  if (ENABLE_CONSOLE_COLOR) {
    // set text colors (foreground/background)
    if (logLevel == LogLevel_FATAL) {
      out << CONSOLE_COLOR_ANSI_ESC_CODES_FATAL_I << CONSOLE_LOG_LEVEL_LABEL_FATAL << CONSOLE_COLOR_ANSI_ESC_CODES_FATAL << ": ";
    }
    else if (logLevel == LogLevel_ERROR) {
      out << CONSOLE_COLOR_ANSI_ESC_CODES_ERROR_I << CONSOLE_LOG_LEVEL_LABEL_ERROR << CONSOLE_COLOR_ANSI_ESC_CODES_ERROR << ": ";
    }
    else if (logLevel == LogLevel_WARNING) {
      out << CONSOLE_COLOR_ANSI_ESC_CODES_WARNING_I << CONSOLE_LOG_LEVEL_LABEL_WARNING << CONSOLE_COLOR_ANSI_ESC_CODES_WARNING << ": ";
    }
    else if (logLevel == LogLevel_NOTE) {
      out << CONSOLE_COLOR_ANSI_ESC_CODES_NOTE_I << CONSOLE_LOG_LEVEL_LABEL_NOTE << CONSOLE_COLOR_ANSI_ESC_CODES_RESET << ": ";
    }
    else if (logLevel == LogLevel_DEBUG) {
      out << CONSOLE_COLOR_ANSI_ESC_CODES_DEBUG_I << CONSOLE_LOG_LEVEL_LABEL_DEBUG << CONSOLE_COLOR_ANSI_ESC_CODES_DEBUG << ": ";
    }
    else if (logLevel == LogLevel_FUNCTION) {
      out << CONSOLE_COLOR_ANSI_ESC_CODES_FUNCTION;
    }
  }
  else {
    if (logLevel == LogLevel_FATAL) {
      out << CONSOLE_LOG_LEVEL_LABEL_FATAL << ": ";
    }
    else if (logLevel == LogLevel_ERROR) {
      out << CONSOLE_LOG_LEVEL_LABEL_ERROR << ": ";
    }
    else if (logLevel == LogLevel_WARNING) {
      out << CONSOLE_LOG_LEVEL_LABEL_WARNING << ": ";
    }
    else if (logLevel == LogLevel_NOTE) {
      out << CONSOLE_LOG_LEVEL_LABEL_NOTE << ": ";
    }
    else if (logLevel == LogLevel_DEBUG) {
      out << CONSOLE_LOG_LEVEL_LABEL_DEBUG << ": ";
    }
  }

  if (logLevel == LogLevel_FUNCTION) {
    out << formatMessage(ts, tid, text, logLevel, functionName, fileName, lineNumber, true, DEFAULT_LOG_FORMAT_CONSOLE_FUNCTION_SUFFIX);
  }
  else {
    out << formatMessage(ts, tid, text, logLevel, functionName, fileName, lineNumber, ENABLE_CONSOLE_TRIMMED);
  }

  if (ENABLE_CONSOLE_COLOR) {
    if (logLevel != LogLevel_NOTE && logLevel != LogLevel_INFO && logLevel != LogLevel_INTERNAL) {
      out << CONSOLE_COLOR_ANSI_ESC_CODES_RESET;
    }
  }
  out << '\n';
}

// -------------------------------------------------------------------------------------------------

SinkQDebugLog::SinkQDebugLog(QObject* parent)
  : Sink(parent)
{
  // qDebug("SinkQDebugLog::SinkQDebugLog");
}

SinkQDebugLog::~SinkQDebugLog()
{
  // qDebug("SinkQDebugLog::~SinkQDebugLog");
}

void SinkQDebugLog::slotLog(const QString& ts, const QString& tid, const QString& text, LogLevel logLevel, const QString& functionName, const QString& fileName, unsigned int lineNumber)
{
  // qDebug("SinkQDebugLog::slotLog");

  if (!ENABLE_LOG_SINK_QDEBUG) {
    return;
  }
  if (!checkLogLevelsEnabled(logLevel)) {
    return;
  }
  if (logLevel != LogLevel_INTERNAL && !checkFilter(text)) {
    return;
  }

  SQTL_MESSAGE_HANDLER_BYPASS; // no loop through an installed message handler
  qDebug("%s", formatMessage(ts, tid, text, logLevel, functionName, fileName, lineNumber).toStdString().c_str());
}

// -------------------------------------------------------------------------------------------------

SinkSignalLog::SinkSignalLog(QObject* parent)
  : Sink(parent)
{
  // qDebug("SinkSignalLog::SinkSignalLog");
}

SinkSignalLog::~SinkSignalLog()
{
  // qDebug("SinkSignalLog::~SinkSignalLog");
}

void SinkSignalLog::slotLog(const QString& ts, const QString& tid, const QString& text, LogLevel logLevel, const QString& functionName, const QString& fileName, unsigned int lineNumber)
{
  // qDebug("SinkSignalLog::slotLog");

  if (!ENABLE_LOG_SINK_SIGNAL) {
    return;
  }
  if (!checkLogLevelsEnabled(logLevel)) {
    return;
  }
  if (logLevel != LogLevel_INTERNAL && !checkFilter(text)) {
    return;
  }

  emit signalLogMessage(logLevel, formatMessage(ts, tid, text, logLevel, functionName, fileName, lineNumber));
}

// -------------------------------------------------------------------------------------------------

SinkSyslogLog::SinkSyslogLog(QObject* parent)
  : Sink(parent)
  , _opened(false)
#ifdef SQTL_SYSLOG_USE_OSLOG
  , _osLog(0) // TODO use C++11 nullptr
#endif
{
  // qDebug("SinkSyslogLog::SinkSyslogLog");
  // openlog() / os_log_create() is called lazily in slotLog, so an application's own syslog setup is not touched while this sink is unused
}

SinkSyslogLog::~SinkSyslogLog()
{
  // qDebug("SinkSyslogLog::~SinkSyslogLog");
#if defined(SQTL_SYSLOG_AVAILABLE) && !defined(SQTL_SYSLOG_USE_OSLOG)
  if (_opened) {
    closelog(); // optional
  }
#endif
  // os_log: the handle is not released, it lives as long as the process
}

#ifdef SQTL_SYSLOG_AVAILABLE
/*static*/ int SinkSyslogLog::syslogPriority(LogLevel logLevel)
{
  switch (logLevel) {
  case LogLevel_FATAL:
    return LOG_CRIT;
  case LogLevel_ERROR:
    return LOG_ERR;
  case LogLevel_WARNING:
    return LOG_WARNING;
  case LogLevel_NOTE:
    return LOG_NOTICE;
  case LogLevel_DEBUG:
    return LOG_DEBUG;
  default:
    return LOG_INFO; // INFO, FUNCTION, INTERNAL
  }
}

#ifdef SQTL_SYSLOG_USE_OSLOG
/*static*/ os_log_type_t SinkSyslogLog::osLogType(LogLevel logLevel)
{
  // unified log types: Fault and Error are shown as such in Console.app
  switch (logLevel) {
  case LogLevel_FATAL:
    return OS_LOG_TYPE_FAULT;
  case LogLevel_ERROR:
    return OS_LOG_TYPE_ERROR;
  case LogLevel_WARNING:
  case LogLevel_NOTE:
    return OS_LOG_TYPE_DEFAULT;
  case LogLevel_DEBUG:
    return OS_LOG_TYPE_DEBUG;
  default:
    return OS_LOG_TYPE_INFO; // INFO, FUNCTION, INTERNAL
  }
}
#endif
#endif

bool SinkSyslogLog::isOpened() const
{
  return _opened;
}

QByteArray SinkSyslogLog::ident() const
{
  return _ident;
}

void SinkSyslogLog::slotLog(const QString& ts, const QString& tid, const QString& text, LogLevel logLevel, const QString& functionName, const QString& fileName, unsigned int lineNumber)
{
  // qDebug("SinkSyslogLog::slotLog");

#ifdef SQTL_SYSLOG_AVAILABLE
  if (!ENABLE_LOG_SINK_SYSLOG) {
    return;
  }
  if (!checkLogLevelsEnabled(logLevel)) {
    return;
  }
  if (logLevel != LogLevel_INTERNAL && !checkFilter(text)) {
    return;
  }

  if (!_opened) {
    _ident = NAME_LOG_SINK_SYSLOG.toUtf8(); // openlog() keeps the pointer
#ifdef SQTL_SYSLOG_USE_OSLOG
    _osLog = _ident.isEmpty() ? OS_LOG_DEFAULT : os_log_create(_ident.constData(), "SimpleQtLogger"); // name is the subsystem
#else
    openlog(_ident.isEmpty() ? NULL : _ident.constData(), LOG_PID, FACILITY_LOG_SINK_SYSLOG);
#endif
    _opened = true;
  }

  const QString message(formatMessage(ts, tid, text, logLevel, functionName, fileName, lineNumber));

#ifdef SQTL_SYSLOG_USE_OSLOG
  os_log_with_type(_osLog, osLogType(logLevel), "%{public}s", message.toStdString().c_str()); // public: not redacted as <private>
#else
  syslog(syslogPriority(logLevel), "%s", message.toStdString().c_str());
#endif
#else
  Q_UNUSED(ts);
  Q_UNUSED(tid);
  Q_UNUSED(text);
  Q_UNUSED(logLevel);
  Q_UNUSED(functionName);
  Q_UNUSED(fileName);
  Q_UNUSED(lineNumber);
#endif
}

// -------------------------------------------------------------------------------------------------

SinkFileLog::SinkFileLog(QObject* parent, const QString& role)
  : Sink(parent)
  , _role(role)
  , _logFileRotationSize(0)
  , _logFileMaxNumber(0)
  , _logFile(0) // TODO use C++11 nullptr
  , _logFileActivity(false)
  , _startMessage(false)
  , _activityCheckTimer(new QTimer(this))
  , _openFailed(false)
{
  // qDebug("SinkFileLog::SinkFileLog");

  // one single-shot timer per sink, re-armed after each check; start() restarts it, so there is never more than one pending check
  _activityCheckTimer->setSingleShot(true);
  _activityCheckTimer->setInterval(CHECK_LOG_FILE_ACTIVITY_INTERVAL);
#if (QT_VERSION >= QT_VERSION_CHECK(5, 0, 0))
  QObject::connect(_activityCheckTimer, &QTimer::timeout, this, &SinkFileLog::slotCheckLogFileActivity);
#else
  QObject::connect(_activityCheckTimer, SIGNAL(timeout()), this, SLOT(slotCheckLogFileActivity()));
#endif
}

SinkFileLog::~SinkFileLog()
{
  // qDebug("SinkFileLog::~SinkFileLog");

  // check close log file
  if (_logFile) {
    if (_logFile->isOpen()) {
      _logFile->close();
    }
    delete _logFile;
    _logFile = 0; // TODO use C++11 nullptr
  }
}

bool SinkFileLog::setLogFileName(const QString& logFileName, unsigned int logFileRotationSize, unsigned int logFileMaxNumber)
{
  // qDebug("SinkFileLog::setLogFileName");
  SQTL_MESSAGE_HANDLER_BYPASS; // log-file state and errors go to the previous message handler

  // check valid log-file name ending
  if (logFileName.right(4) != ".log") {
    qWarning() << "Name of log-file not ending with '.log'" << logFileName << "role" << _role;
    return false;
  }

  _logFileName = logFileName;
  _logFileRotationSize = logFileRotationSize;
  _logFileMaxNumber = logFileMaxNumber;

  // check valid number ranges
  if (_logFileRotationSize < 100) {
    _logFileRotationSize = 100;
  }
  if (_logFileMaxNumber < 1) {
    _logFileMaxNumber = 1;
  }
  if (_logFileMaxNumber > 99) {
    _logFileMaxNumber = 99;
  }

  _openFailed = false; // a new log-file name gets its own open-failure warning
  return checkLogFileOpen();
}

void SinkFileLog::slotLog(const QString& ts, const QString& tid, const QString& text, LogLevel logLevel, const QString& functionName, const QString& fileName, unsigned int lineNumber)
{
  // qDebug("SinkFileLog::slotLog");

  if (!ENABLE_LOG_SINK_FILE) {
    return;
  }
  if (!checkLogLevelsEnabled(logLevel)) {
    return;
  }
  if (logLevel != LogLevel_INTERNAL && !checkFilter(text)) {
    return;
  }

  // stream (append) to log file
  if (_logFile && _logFile->isOpen()) {
    QTextStream out(_logFile);
#if (QT_VERSION >= QT_VERSION_CHECK(6, 0, 0))
    out.setEncoding(QStringConverter::Utf8); // default
#else
    out.setCodec("UTF-8");
#endif
    out << formatMessage(ts, tid, text, logLevel, functionName, fileName, lineNumber) << '\n';
    _logFileActivity = true;
  }
}

bool SinkFileLog::checkLogFileOpen()
{
  // qDebug("SinkFileLog::checkLogFileOpen");
  SQTL_MESSAGE_HANDLER_BYPASS; // log-file state and errors go to the previous message handler

  // check close and open log file
  if (_logFile) {
    if (_logFile->isOpen()) {
      _logFile->close();
    }
    delete _logFile;
  }

  // open log-file
  _logFile = new QFile(_logFileName);
  if (!_logFile->open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) {
    delete _logFile;
    _logFile = 0; // TODO use C++11 nullptr
    if (!_openFailed) {
      _openFailed = true;
      qWarning() << "Open log-file failed! Retrying every" << CHECK_LOG_FILE_ACTIVITY_INTERVAL << "ms" << _logFileName << "role" << _role;
    }
  }

  if (!_logFile) {
    _activityCheckTimer->start(); // retry
    return false;
  }

  if (ENABLE_CONSOLE_LOG_FILE_STATE) {
    qDebug() << "Current log-file:" << _logFileName << "role" << _role;
  }

  _activityCheckTimer->start();

  if (!_startMessage) {
    _startMessage = true;
    slotLog(SimpleQtLogger::timeStamp(), SimpleQtLogger::threadId(), QString("Start file-log '%1'").arg(_role), LogLevel_INTERNAL, "", "", 0);
  }

  if (_openFailed) {
    _openFailed = false;
    slotLog(SimpleQtLogger::timeStamp(), SimpleQtLogger::threadId(), QString("Log-file '%1' re-opened after open failure (messages in between are lost)").arg(_role), LogLevel_INTERNAL, "", "", 0);
  }

  return true;
}

// Insert the rolling number in front of the ".log" ending only (not elsewhere in the path)
static QString rolledLogFileName(const QString& logFileName, unsigned int number)
{
  return logFileName.left(logFileName.size() - 4) + QString("_%1.log").arg(number, 2, 10, QLatin1Char('0'));
}

void SinkFileLog::checkLogFileRolling()
{
  // qDebug("SinkFileLog::checkLogFileRolling");
  SQTL_MESSAGE_HANDLER_BYPASS; // log-file state and errors go to the previous message handler

  if (!_logFile) {
    return;
  }

  // check current log-file size
  QFileInfo logFileInfo(*_logFile);
  qint64 logFileSize = logFileInfo.size();

  if (logFileSize < _logFileRotationSize) {
    _activityCheckTimer->start();
    return;
  }
  slotLog(SimpleQtLogger::timeStamp(), SimpleQtLogger::threadId(), QString("Current log-file '%1' size=%2 (rotation-size=%3) --> rolling").arg(_role).arg(logFileSize).arg(_logFileRotationSize), LogLevel_INTERNAL, "", "", 0);

#if (QT_VERSION >= QT_VERSION_CHECK(5, 4, 0))
  QElapsedTimer timeRolling;
#else
  QTime timeRolling;
#endif
  timeRolling.start();

  // handle file rolling

  // delete last file
  QString logFileName = rolledLogFileName(_logFileName, _logFileMaxNumber);
  if (QFile::exists(logFileName)) {
    if (QFile::remove(logFileName)) {
      if (ENABLE_CONSOLE_LOG_FILE_STATE) {
        qDebug() << "Removed" << logFileName << "role" << _role;
      }
    }
    else {
      qWarning() << "ERROR: Remove" << logFileName << "role" << _role;
    }
  }

  // rolling files
  for (int i = _logFileMaxNumber - 1; i > 0; --i) {
    QString logFileNameFrom = rolledLogFileName(_logFileName, i);
    QString logFileNameTo = rolledLogFileName(_logFileName, i + 1);
    if (QFile::exists(logFileNameFrom)) {
      if (QFile::rename(logFileNameFrom, logFileNameTo)) {
        if (ENABLE_CONSOLE_LOG_FILE_STATE) {
          qDebug() << "Moved" << logFileNameFrom << "to" << logFileNameTo << "role" << _role;
        }
      }
      else {
        qWarning() << "ERROR: Move" << logFileNameFrom << "to" << logFileNameTo << "role" << _role;
      }
    }
  }

  _logFile->close();

  // move first file
  QString logFileNameTo = rolledLogFileName(_logFileName, 1);
  if (QFile::exists(_logFileName)) {
    if (QFile::rename(_logFileName, logFileNameTo)) {
      if (ENABLE_CONSOLE_LOG_FILE_STATE) {
        qDebug() << "Moved" << _logFileName << "to" << logFileNameTo << "role" << _role;
      }
    }
    else {
      qWarning() << "ERROR: Move" << _logFileName << "to" << logFileNameTo << "role" << _role;
    }
  }

  checkLogFileOpen();

  slotLog(SimpleQtLogger::timeStamp(), SimpleQtLogger::threadId(), QString("Log-file '%1' rolling done (time elapsed: %2 ms)").arg(_role).arg(timeRolling.elapsed()), LogLevel_INTERNAL, "", "", 0);
}

void SinkFileLog::slotCheckLogFileActivity()
{
  // qDebug("SinkFileLog::slotCheckLogFileActivity");

  if (!_logFile) {
    if (!_logFileName.isEmpty()) {
      checkLogFileOpen(); // retry; re-arms the timer in both outcomes
    }
    return;
  }

  if (_logFileActivity) {
    _logFileActivity = false;
    checkLogFileRolling();
    return;
  }

  _activityCheckTimer->start();
}

// -------------------------------------------------------------------------------------------------

// Thread-id of the calling thread as an unsigned integer as wide as a pointer.
// Qt::HANDLE is a pointer: convert it via quintptr, a direct cast to a wider integer may sign-extend it (e.g. GCC on 32-bit).
static quintptr currentThreadIdValue()
{
  return reinterpret_cast<quintptr>(QThread::currentThreadId());
}

SimpleQtLogger* SimpleQtLogger::instance = 0; // TODO use C++11 nullptr

/*static*/ SimpleQtLogger* SimpleQtLogger::createInstance(QObject* parent)
{
  if (instance) {
    delete instance;
  }
  instance = new SimpleQtLogger(parent);
  return instance;
}

/*static*/ SimpleQtLogger* SimpleQtLogger::getInstance()
{
  return instance;
}

SimpleQtLogger::SimpleQtLogger(QObject* parent)
  : QObject(parent)
{
  // qDebug("SimpleQtLogger::SimpleQtLogger");

  qRegisterMetaType<LogLevel>("LogLevel"); // to use type in Qt::QueuedConnection
  qRegisterMetaType<LogLevel>("simpleqtlogger::LogLevel"); // name used by signalLogMessage (sink signal-log)

  _sinkConsoleLog = new SinkConsoleLog(this);
  _sinkQDebugLog = new SinkQDebugLog(this);
  _sinkSignalLog = new SinkSignalLog(this);
#ifdef SQTL_SYSLOG_AVAILABLE
  _sinkSyslogLog = new SinkSyslogLog(this);
#endif

  _sinkConsoleLog->setLogFormat(DEFAULT_LOG_FORMAT_CONSOLE, DEFAULT_LOG_FORMAT_INTERNAL);
#ifdef SQTL_SYSLOG_AVAILABLE
  _sinkSyslogLog->setLogFormat(DEFAULT_LOG_FORMAT_SYSLOG, DEFAULT_LOG_FORMAT_SYSLOG);
#endif

  // Qt::ConnectionType is Qt::AutoConnection (Default)
  // If the receiver lives in the thread that emits the signal, Qt::DirectConnection is used.
  // Otherwise, Qt::QueuedConnection is used. The connection type is determined when the signal is emitted.
#if ENABLE_SQTL_LOG_SINK_CONSOLE > 0
  QObject::connect(this, SIGNAL(signalLog(const QString&, const QString&, const QString&, LogLevel, const QString&, const QString&, unsigned int)),
                   _sinkConsoleLog, SLOT(slotLog(const QString&, const QString&, const QString&, LogLevel, const QString&, const QString&, unsigned int)));
#endif
#if ENABLE_SQTL_LOG_SINK_QDEBUG > 0
  QObject::connect(this, SIGNAL(signalLog(const QString&, const QString&, const QString&, LogLevel, const QString&, const QString&, unsigned int)),
                   _sinkQDebugLog, SLOT(slotLog(const QString&, const QString&, const QString&, LogLevel, const QString&, const QString&, unsigned int)));
#endif
#if ENABLE_SQTL_LOG_SINK_SIGNAL > 0
  QObject::connect(this, SIGNAL(signalLog(const QString&, const QString&, const QString&, LogLevel, const QString&, const QString&, unsigned int)),
                   _sinkSignalLog, SLOT(slotLog(const QString&, const QString&, const QString&, LogLevel, const QString&, const QString&, unsigned int)));
#endif
#if ENABLE_SQTL_LOG_SINK_SYSLOG > 0
#ifdef SQTL_SYSLOG_AVAILABLE
  QObject::connect(this, SIGNAL(signalLog(const QString&, const QString&, const QString&, LogLevel, const QString&, const QString&, unsigned int)),
                   _sinkSyslogLog, SLOT(slotLog(const QString&, const QString&, const QString&, LogLevel, const QString&, const QString&, unsigned int)));
#endif
#endif

  addSinkFileLog("main");
}

SimpleQtLogger::~SimpleQtLogger()
{
  // qDebug("SimpleQtLogger::~SimpleQtLogger");
  if (instance == this) {
    instance = 0; // TODO use C++11 nullptr
  }
}

void SimpleQtLogger::addSinkFileLog(const QString& role)
{
  // qDebug("SimpleQtLogger::addSinkFileLog");

  if (_sinkFileLogMap.contains(role)) {
    return;
  }

  _sinkFileLogMap[role] = new SinkFileLog(this, role);

#if ENABLE_SQTL_LOG_SINK_FILE > 0
  QObject::connect(this, SIGNAL(signalLog(const QString&, const QString&, const QString&, LogLevel, const QString&, const QString&, unsigned int)),
                   _sinkFileLogMap[role], SLOT(slotLog(const QString&, const QString&, const QString&, LogLevel, const QString&, const QString&, unsigned int)));
#endif
}

void SimpleQtLogger::setLogFormat_file(const QString& logFormat, const QString& logFormatInt)
{
  // qDebug("SimpleQtLogger::setLogFormat_file");
  setLogFormat_file("main", logFormat, logFormatInt);
}

void SimpleQtLogger::setLogFormat_file(const QString& role, const QString& logFormat, const QString& logFormatInt)
{
  // qDebug("SimpleQtLogger::setLogFormat_file");
  if (_sinkFileLogMap.contains(role)) {
    _sinkFileLogMap[role]->setLogFormat(logFormat, logFormatInt);
  }
}

void SimpleQtLogger::setLogFormat_console(const QString& logFormat, const QString& logFormatInt)
{
  // qDebug("SimpleQtLogger::setLogFormat_console");
  _sinkConsoleLog->setLogFormat(logFormat, logFormatInt);
}

void SimpleQtLogger::setLogFormat_qDebug(const QString& logFormat, const QString& logFormatInt)
{
  // qDebug("SimpleQtLogger::setLogFormat_qDebug");
  _sinkQDebugLog->setLogFormat(logFormat, logFormatInt);
}

void SimpleQtLogger::setLogFormat_signal(const QString& logFormat, const QString& logFormatInt)
{
  // qDebug("SimpleQtLogger::setLogFormat_signal");
  _sinkSignalLog->setLogFormat(logFormat, logFormatInt);
}

void SimpleQtLogger::setLogFormat_syslog(const QString& logFormat, const QString& logFormatInt)
{
  // qDebug("SimpleQtLogger::setLogFormat_syslog");
#ifdef SQTL_SYSLOG_AVAILABLE
  _sinkSyslogLog->setLogFormat(logFormat, logFormatInt);
#else
  Q_UNUSED(logFormat);
  Q_UNUSED(logFormatInt);
#endif
}

void SimpleQtLogger::setLogLevels_file(const EnableLogLevels& enableLogLevels)
{
  // qDebug("SimpleQtLogger::setLogLevels_file");
  setLogLevels_file("main", enableLogLevels);
}

void SimpleQtLogger::setLogLevels_file(const QString& role, const EnableLogLevels& enableLogLevels)
{
  // qDebug("SimpleQtLogger::setLogLevels_file");
  if (_sinkFileLogMap.contains(role)) {
    _sinkFileLogMap[role]->setLogLevels(enableLogLevels);
  }
}

void SimpleQtLogger::setLogLevels_console(const EnableLogLevels& enableLogLevels)
{
  // qDebug("SimpleQtLogger::setLogLevels_console");
  _sinkConsoleLog->setLogLevels(enableLogLevels);
}

void SimpleQtLogger::setLogLevels_qDebug(const EnableLogLevels& enableLogLevels)
{
  // qDebug("SimpleQtLogger::setLogLevels_qDebug");
  _sinkQDebugLog->setLogLevels(enableLogLevels);
}

void SimpleQtLogger::setLogLevels_signal(const EnableLogLevels& enableLogLevels)
{
  // qDebug("SimpleQtLogger::setLogLevels_signal");
  _sinkSignalLog->setLogLevels(enableLogLevels);
}

void SimpleQtLogger::setLogLevels_syslog(const EnableLogLevels& enableLogLevels)
{
  // qDebug("SimpleQtLogger::setLogLevels_syslog");
#ifdef SQTL_SYSLOG_AVAILABLE
  _sinkSyslogLog->setLogLevels(enableLogLevels);
#else
  Q_UNUSED(enableLogLevels);
#endif
}

EnableLogLevels SimpleQtLogger::getLogLevels_file() const // main
{
  // qDebug("SimpleQtLogger::getLogLevels_file");
  return getLogLevels_file("main");
}

EnableLogLevels SimpleQtLogger::getLogLevels_file(const QString& role) const
{
  // qDebug("SimpleQtLogger::getLogLevels_file");
  if (_sinkFileLogMap.contains(role)) {
    return _sinkFileLogMap[role]->getLogLevels();
  }
  else {
    return ENABLE_LOG_LEVELS;
  }
}

EnableLogLevels SimpleQtLogger::getLogLevels_console() const
{
  // qDebug("SimpleQtLogger::getLogLevels_console");
  return _sinkConsoleLog->getLogLevels();
}

EnableLogLevels SimpleQtLogger::getLogLevels_qDebug() const
{
  // qDebug("SimpleQtLogger::getLogLevels_qDebug");
  return _sinkQDebugLog->getLogLevels();
}

EnableLogLevels SimpleQtLogger::getLogLevels_signal() const
{
  // qDebug("SimpleQtLogger::getLogLevels_signal");
  return _sinkSignalLog->getLogLevels();
}

EnableLogLevels SimpleQtLogger::getLogLevels_syslog() const
{
  // qDebug("SimpleQtLogger::getLogLevels_syslog");
#ifdef SQTL_SYSLOG_AVAILABLE
  return _sinkSyslogLog->getLogLevels();
#else
  return ENABLE_LOG_LEVELS;
#endif
}

#if (QT_VERSION >= QT_VERSION_CHECK(5, 0, 0))
bool SimpleQtLogger::addLogFilter_file(const QRegularExpression& re)
{
  // qDebug("SimpleQtLogger::addLogFilter_file");
  return addLogFilter_file("main", re);
}

bool SimpleQtLogger::addLogFilter_file(const QString& role, const QRegularExpression& re)
{
  // qDebug("SimpleQtLogger::addLogFilter_file");
  if (!re.isValid()) {
    return false;
  }
  if (_sinkFileLogMap.contains(role)) {
    return _sinkFileLogMap[role]->addLogFilter(re);
  }
  return false;
}

bool SimpleQtLogger::addLogFilter_console(const QRegularExpression& re)
{
  // qDebug("SimpleQtLogger::addLogFilter_console");
  if (!re.isValid()) {
    return false;
  }
  return _sinkConsoleLog->addLogFilter(re);
}

bool SimpleQtLogger::addLogFilter_qDebug(const QRegularExpression& re)
{
  // qDebug("SimpleQtLogger::addLogFilter_qDebug");
  if (!re.isValid()) {
    return false;
  }
  return _sinkQDebugLog->addLogFilter(re);
}

bool SimpleQtLogger::addLogFilter_signal(const QRegularExpression& re)
{
  // qDebug("SimpleQtLogger::addLogFilter_signal");
  if (!re.isValid()) {
    return false;
  }
  return _sinkSignalLog->addLogFilter(re);
}

bool SimpleQtLogger::addLogFilter_syslog(const QRegularExpression& re)
{
  // qDebug("SimpleQtLogger::addLogFilter_syslog");
#ifdef SQTL_SYSLOG_AVAILABLE
  if (!re.isValid()) {
    return false;
  }
  return _sinkSyslogLog->addLogFilter(re);
#else
  Q_UNUSED(re);
  return false;
#endif
}
#endif

bool SimpleQtLogger::setLogFileName(const QString& logFileName, unsigned int logFileRotationSize, unsigned int logFileMaxNumber)
{
  // qDebug("SimpleQtLogger::setLogFileName");
  return setLogFileName("main", logFileName, logFileRotationSize, logFileMaxNumber);
}

bool SimpleQtLogger::setLogFileName(const QString& role, const QString& logFileName, unsigned int logFileRotationSize, unsigned int logFileMaxNumber)
{
  // qDebug("SimpleQtLogger::setLogFileName");
  if (_sinkFileLogMap.contains(role) && _sinkFileLogMap[role]->setLogFileName(logFileName, logFileRotationSize, logFileMaxNumber)) {
    // log(QString("Start file-log '%1'").arg(role), LogLevel_INTERNAL, "", "", 0);
    return true;
  }
  return false;
}

bool SimpleQtLogger::connectSinkSignalLog(const QObject* receiver, const char* method, Qt::ConnectionType type)
{
  // qDebug("SimpleQtLogger::connectSinkSignalLog");
  return QObject::connect(_sinkSignalLog, SIGNAL(signalLogMessage(simpleqtlogger::LogLevel, const QString&)), receiver, method, type);
}

/*static*/ QString SimpleQtLogger::timeStamp()
{
  // qDebug("SimpleQtLogger::timeStamp");

  // time-stamp
  QDateTime dateTime = QDateTime::currentDateTime(); // or better use QDateTime::currentDateTimeUtc() instead
  return dateTime.toString("yyyy-MM-dd hh:mm:ss.zzz");
}

/*static*/ QString SimpleQtLogger::threadId()
{
  // qDebug("SimpleQtLogger::threadId");

  // thread-id in hexadecimal, as wide as a pointer: 16 digits on 64-bit, 8 digits on 32-bit
  return QString("%1").arg(static_cast<qulonglong>(currentThreadIdValue()), static_cast<int>(sizeof(quintptr) * 2), 16, QLatin1Char('0'));
}

/*static*/ QString SimpleQtLogger::toHexdump(const QByteArray& ba)
{
  // qDebug("SimpleQtLogger::toHexdump");
  QString hexdump(QString("Size: %1").arg(ba.size()));

  QString text;
  int offset = 0;
  for (int i = 0; i < ba.size(); ++i) {
    if (i % 16 == 0) {
      hexdump.append(QString("\n%1 ").arg(i, 8, 16, QLatin1Char('0')));
      offset = 0;
    }
    if (offset == 8) {
      hexdump.append(" ");
      text.append(" ");
    }
    hexdump.append(QString(" %1").arg((unsigned char)ba[i], 2, 16, QLatin1Char('0')));
    if (ba[i] < 32 || ba[i] > 126) {
      text.append('.');
    }
    else {
      text.append(ba[i]);
    }
    ++offset;
    if (offset >= 16) {
      hexdump.append(QString("  %1").arg(text));
      text.clear();
    }
    // handle remaining
    if (i + 1 >= ba.size() && offset <= 15) {
      if (offset <= 8) {
        hexdump.append(" ");
      }
      hexdump.append(QString("%1  %2").arg(QString(3 * (16 - offset), ' ')).arg(text));
    }
  }

  return hexdump;
}

void SimpleQtLogger::log(const QString& text, LogLevel logLevel, const QString& functionName, const char* fileName, unsigned int lineNumber)
{
  // qDebug("SimpleQtLogger::log");

  // thread-safe

  emit signalLog(timeStamp(), threadId(), text, logLevel, functionName, fileName, lineNumber);
}

#if (QT_VERSION >= QT_VERSION_CHECK(5, 0, 0))
static bool messageHandlerInstalled = false;
static QtMessageHandler previousMessageHandler = 0; // TODO use C++11 nullptr

static void callPreviousMessageHandler(QtMsgType type, const QMessageLogContext& context, const QString& msg)
{
  if (previousMessageHandler) {
    previousMessageHandler(type, context, msg);
  }
  else {
    fprintf(stderr, "%s\n", msg.toLocal8Bit().constData()); // older Qt 5 returns no default handler
    fflush(stderr);
  }
}

// compile-time log-level (hard), as checked by the log-macros
static bool logLevelEnabledHard(LogLevel logLevel)
{
  switch (logLevel) {
  case LogLevel_FATAL:
    return ENABLE_SQTL_LOG_LEVEL_FATAL > 0;
  case LogLevel_ERROR:
    return ENABLE_SQTL_LOG_LEVEL_ERROR > 0;
  case LogLevel_WARNING:
    return ENABLE_SQTL_LOG_LEVEL_WARNING > 0;
  case LogLevel_INFO:
    return ENABLE_SQTL_LOG_LEVEL_INFO > 0;
  case LogLevel_DEBUG:
    return ENABLE_SQTL_LOG_LEVEL_DEBUG > 0;
  default:
    return true; // not mapped from Qt messages
  }
}

static void messageHandler(QtMsgType type, const QMessageLogContext& context, const QString& msg)
{
  SimpleQtLogger* logger = SimpleQtLogger::getInstance();
  if (!logger || MessageHandlerBypass::active()) {
    callPreviousMessageHandler(type, context, msg);
    return;
  }

  LogLevel logLevel = SimpleQtLogger::logLevelFromMsgType(type);
  if (logLevelEnabledHard(logLevel) && ENABLE_LOG_LEVELS.enabled(logLevel)) {
    // context is only filled in debug builds (or with QT_MESSAGELOGCONTEXT); QML gives the .qml file
    logger->log(msg, logLevel, QString::fromUtf8(context.function ? context.function : ""), context.file ? context.file : "", context.line > 0 ? context.line : 0);
  }

  if (type == QtFatalMsg) {
    callPreviousMessageHandler(type, context, msg); // Qt aborts after the handler returns, show it on the console too
  }
}

/*static*/ void SimpleQtLogger::installMessageHandler()
{
  if (messageHandlerInstalled) {
    return;
  }
  previousMessageHandler = qInstallMessageHandler(messageHandler);
  messageHandlerInstalled = true;
}

/*static*/ void SimpleQtLogger::uninstallMessageHandler()
{
  if (!messageHandlerInstalled) {
    return;
  }
  qInstallMessageHandler(previousMessageHandler);
  previousMessageHandler = 0; // TODO use C++11 nullptr
  messageHandlerInstalled = false;
}

/*static*/ bool SimpleQtLogger::isMessageHandlerInstalled()
{
  return messageHandlerInstalled;
}

/*static*/ LogLevel SimpleQtLogger::logLevelFromMsgType(QtMsgType type)
{
  switch (type) {
  case QtDebugMsg:
    return LogLevel_DEBUG;
#if (QT_VERSION >= QT_VERSION_CHECK(5, 5, 0))
  case QtInfoMsg:
    return LogLevel_INFO;
#endif
  case QtWarningMsg:
    return LogLevel_WARNING;
  case QtCriticalMsg:
    return LogLevel_ERROR;
  case QtFatalMsg:
    return LogLevel_FATAL;
  default:
    return LogLevel_WARNING;
  }
}
#endif

#if ENABLE_SQTL_LOG_LEVEL_FUNCTION > 0
bool SimpleQtLogger::logFuncBegin(const QString& text, const QString& functionName, const QString& fileName, unsigned int lineNumber)
{
  // qDebug("SimpleQtLogger::logFuncBegin");

  // thread-safe

  if (!ENABLE_FUNCTION_STACK_TRACE) {
    log(QString("%1").arg(text), LogLevel_FUNCTION, functionName, fileName.toStdString().c_str(), lineNumber);
    return false;
  }

  unsigned int stackDepthThread;
  {
    QMutexLocker locker(&_mutex);
    // adjust stack-trace depth (++ before log)
    unsigned int& value = _stackDepth[currentThreadIdValue()];
    stackDepthThread = ++value;
  }

  QString stackDepth("");
  for (unsigned int i = 1; i < stackDepthThread; ++i) {
    stackDepth += STACK_DEPTH_CHAR;
  }
  if (text.isEmpty()) {
    log(QString("%1\\").arg(stackDepth), LogLevel_FUNCTION, functionName, fileName.toStdString().c_str(), lineNumber);
  }
  else {
    log(QString("%1\\ %2").arg(stackDepth).arg(text), LogLevel_FUNCTION, functionName, fileName.toStdString().c_str(), lineNumber);
  }
  return true;
}

void SimpleQtLogger::logFuncEnd(const QString& text, const QString& functionName, const QString& fileName, unsigned int lineNumber)
{
  // qDebug("SimpleQtLogger::logFuncEnd");

  // thread-safe

  // called only if logFuncBegin incremented the stack-depth, so always decrement (keep begin/end balanced)
  unsigned int stackDepthThread;
  {
    QMutexLocker locker(&_mutex);
    // adjust stack-trace depth (-- after log), never below 0 (e.g. logger instance re-created in between)
    const quintptr tid = currentThreadIdValue();
    unsigned int& value = _stackDepth[tid];
    stackDepthThread = value;
    if (value > 0) {
      --value;
    }
    if (value == 0) {
      _stackDepth.remove(tid); // back at top level, drop entry (thread-ids may come and go)
    }
  }

  // log-level may have been disabled at run-time in between
  if (!ENABLE_LOG_LEVELS.logLevel_FUNCTION) {
    return;
  }

  QString stackDepth("");
  for (unsigned int i = 1; i < stackDepthThread; ++i) {
    stackDepth += STACK_DEPTH_CHAR;
  }
  if (text.isEmpty()) {
    log(QString("%1/").arg(stackDepth), LogLevel_FUNCTION, functionName, fileName.toStdString().c_str(), lineNumber);
  }
  else {
    log(QString("%1/ %2").arg(stackDepth).arg(text), LogLevel_FUNCTION, functionName, fileName.toStdString().c_str(), lineNumber);
  }
}
#endif

// -------------------------------------------------------------------------------------------------

#if ENABLE_SQTL_LOG_LEVEL_FUNCTION > 0
SimpleQtLoggerFunc::SimpleQtLoggerFunc(const QString& text, const QString& functionName, const QString& fileName, unsigned int lineNumber)
  : _text(text)
  , _functionName(functionName)
  , _fileName(fileName)
  , _lineNumber(lineNumber)
  , _depthIncremented(false)
{
  // qDebug("SimpleQtLoggerFunc::SimpleQtLoggerFunc");
  SimpleQtLogger* logger = SimpleQtLogger::getInstance();
  if (ENABLE_SQTL_LOG_LEVEL_FUNCTION && ENABLE_LOG_LEVELS.logLevel_FUNCTION && logger) {
    _depthIncremented = logger->logFuncBegin(_text, _functionName, _fileName, _lineNumber);
  }
}

SimpleQtLoggerFunc::~SimpleQtLoggerFunc()
{
  // qDebug("SimpleQtLoggerFunc::~SimpleQtLoggerFunc");
  // decide on the state at construction time, not on the current run-time flags, to keep begin/end balanced
  SimpleQtLogger* logger = SimpleQtLogger::getInstance();
  if (_depthIncremented && logger) {
    logger->logFuncEnd(_text, _functionName, _fileName, _lineNumber);
  }
}
#endif

} // namespace simpleqtlogger
