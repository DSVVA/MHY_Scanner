#pragma once

#include <functional>

#include <QMutex>
#include <QThread>

#include "ApiDefs.hpp"
#include "ConfigDate.h"
#include "ScannerBase.hpp"
#include "MhyApi.hpp"

class QRCodeForScreen final :
    public QThread,
    public ScannerBase
{
    Q_OBJECT
public:
    QRCodeForScreen(QObject* parent);
    ~QRCodeForScreen();
    Q_DISABLE_COPY_MOVE(QRCodeForScreen)

    void setLoginInfo1(const std::string& uid, const std::string& mid, const std::string& token);
    void setLoginInfo(const std::string& uid, const std::string& stoken, const std::string& name);
    void setServerType(const ServerType servertype);
    void continueLastLogin();
    void run();
    void stop();

signals:
    void loginResults(const ScanRet ret);
    void loginConfirm(const GameType gameType, bool b);

private:
    ConfigDate* m_config;
    void LoginOfficial();
    void LoginBH3BiliBili();
    std::atomic<bool> m_stop;
    std::string m_name;
    GameType m_gametype{ GameType::UNKNOW };
    ServerType servertype{};
    ScanRet ret{ ScanRet::UNKNOW };
    const int threadNumber{ 1 };
};