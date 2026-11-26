#include "QRCodeForScreen.h"

#include <chrono>
#include <thread>

#include <QFuture>
#include <QtConcurrent/QtConcurrent>
#include <QThreadPool>
#include <ReadBarcode.h>
#include <BarcodeFormat.h>
#include <opencv2/opencv.hpp>

#include "ScreenScan.h"
#include "ScreenShotDXGI.hpp"

QRCodeForScreen::QRCodeForScreen(QObject* parent) :
    QThread(parent),
    m_stop(false)
{
    m_config = &ConfigDate::getInstance();
}

QRCodeForScreen::~QRCodeForScreen()
{
    if (!this->isInterruptionRequested())
    {
        m_stop.store(false);
    }
    this->requestInterruption();
    this->wait();
}

void QRCodeForScreen::setLoginInfo1(const std::string& uid, const std::string& mid, const std::string& token)
{
    this->uid = uid;
    this->stoken = token;
    this->mid = mid;
}

void QRCodeForScreen::setLoginInfo(const std::string& uid, const std::string& token, const std::string& name)
{
    this->uid = uid;
    this->stoken = token;
    this->m_name = name;
}

void QRCodeForScreen::LoginOfficial()
{
    QThreadPool threadPool;
    threadPool.setMaxThreadCount(threadNumber);
    std::mutex mtx;
    ScreenShotDXGI screenshotdxgi;
    int w{ 0 };
    int h{ 0 };
    screenshotdxgi.InitDevice();
    screenshotdxgi.InitDupl(0, w, h);
    long mBufferSize = w * h * 4;
    uint8_t* mBuffer = new UCHAR[mBufferSize];
    while (m_stop.load())
    {
        screenshotdxgi.getFrame(100);
        screenshotdxgi.copyFrameToBuffer(&mBuffer, mBufferSize);
        cv::Mat img = cv::Mat(h, w, CV_8UC4, mBuffer).clone();
#ifndef SHOW
        cv::imshow("Video_Stream", img);
        cv::waitKey(1);
#endif
        threadPool.tryStart([&, img = std::move(img)]() {
            auto result = ZXing::ReadBarcode({ img.data, img.cols, img.rows, ZXing::ImageFormat::BGRA, static_cast<int>(img.step) },
                                             ZXing::ReaderOptions()
                                                 .setFormats(ZXing::BarcodeFormat::QRCode)
                                                 .setBinarizer(ZXing::Binarizer::FixedThreshold));
            const std::string& qrcodeText = result.text();
            if (qrcodeText.size() < 85)
            {
                return;
            }
            std::string_view view(qrcodeText.c_str() + 79, 3);
            if (!setGameType.contains(view))
            {
                return;
            }
            setGameType[view]();
            const std::string_view ticket(qrcodeText.data() + qrcodeText.size() - 24, 24);
            if (lastTicket == ticket)
            {
                return;
            }
            if (mtx.try_lock())
            {
                if (!m_stop.load())
                {
                    mtx.unlock();
                    return;
                }
                std::string pUrl = PandaScanQRCode(scanUrl.data(), ticket, gameType);
                if (!pUrl.empty())
                {
                    passportUrl = pUrl;
                    lastTicket = ticket;
                    nlohmann::json config = nlohmann::json::parse(m_config->getConfig());
                    if (config["auto_login"])
                    {
                        continueLastLogin();
                    }
                    else
                    {
                        emit loginConfirm(gameType, true);
                    }
                }
                else
                {
                    emit loginResults(ScanRet::FAILURE_1);
                }
                stop();
                mtx.unlock();
            }
        });
        screenshotdxgi.doneWithFrame();
    }
    delete[] mBuffer;
}

void QRCodeForScreen::LoginBH3BiliBili()
{
    QThreadPool threadPool;
    threadPool.setMaxThreadCount(threadNumber);
    std::mutex mtx;
    ScreenShotDXGI screenshotdxgi;
    int w{ 0 };
    int h{ 0 };
    screenshotdxgi.InitDevice();
    screenshotdxgi.InitDupl(0, w, h);
    long mBufferSize = w * h * 4;
    uint8_t* mBuffer = new UCHAR[mBufferSize];
    while (m_stop.load())
    {
        screenshotdxgi.getFrame(100);
        screenshotdxgi.copyFrameToBuffer(&mBuffer, mBufferSize);
        cv::Mat img = cv::Mat(h, w, CV_8UC4, mBuffer).clone();
#ifndef SHOW
        cv::imshow("Video_Stream", img);
        cv::waitKey(1);
#endif
        threadPool.tryStart([&, img = std::move(img)]() {
            auto result = ZXing::ReadBarcode({ img.data, img.cols, img.rows, ZXing::ImageFormat::BGRA, static_cast<int>(img.step) },
                                             ZXing::ReaderOptions()
                                                 .setFormats(ZXing::BarcodeFormat::QRCode)
                                                 .setBinarizer(ZXing::Binarizer::FixedThreshold));
            const std::string& qrcodeText = result.text();
            if (qrcodeText.size() < 85)
            {
                return;
            }
            if (std::string_view view(qrcodeText.c_str() + 79, 3); view != "8F3")
            {
                return;
            }
            const std::string& ticket = qrcodeText.substr(qrcodeText.length() - 24);
            if (lastTicket == ticket)
            {
                return;
            }
            if (mtx.try_lock())
            {
                if (!m_stop.load())
                {
                    mtx.unlock();
                    return;
                }
                if (ret = scanCheck(ticket); ret == ScanRet::SUCCESS)
                {
                    lastTicket = ticket;
                    nlohmann::json config = nlohmann::json::parse(m_config->getConfig());
                    if (config["auto_login"])
                    {
                        continueLastLogin();
                    }
                    else
                    {
                        emit loginConfirm(GameType::Honkai3_BiliBili, true);
                    }
                }
                else
                {
                    emit loginResults(ScanRet::FAILURE_1);
                }
                stop();
                mtx.unlock();
            }
        });
        screenshotdxgi.doneWithFrame();
    }
    delete[] mBuffer;
}

void QRCodeForScreen::continueLastLogin()
{
    switch (servertype)
    {
        using enum ServerType;
    case Official:
    {
        if (!QRCodeLogin<QRLoginAction::Scan>(stoken, mid, passportUrl))
        {
            Q_EMIT loginResults(ScanRet::FAILURE_2);
            break;
        }
        if (QRCodeLogin<QRLoginAction::Confirm>(stoken, mid, passportUrl))
        {
            Q_EMIT loginResults(ScanRet::SUCCESS);
        }
        else
        {
            Q_EMIT loginResults(ScanRet::FAILURE_2);
        }
    }
    break;
    case BH3_BiliBili:
    {
        ret = scanConfirm(lastTicket, uid, stoken, m_name);
        Q_EMIT loginResults(ret);
    }
    break;
    default:
        break;
    }
}

void QRCodeForScreen::run()
{
    ret = ScanRet::UNKNOW;
    m_stop.store(true);
#ifndef SHOW
    cv::namedWindow("Video_Stream", cv::WINDOW_AUTOSIZE);
#endif
    switch (servertype)
    {
    case ServerType::Official:
        LoginOfficial();
        break;
    case ServerType::BH3_BiliBili:
        LoginBH3BiliBili();
        break;
    default:
        break;
    }
#ifndef SHOW
    cv::destroyWindow("Video_Stream");
#endif
}

void QRCodeForScreen::stop()
{
    m_stop.store(false);
}

void QRCodeForScreen::setServerType(const ServerType servertype)
{
    this->servertype = servertype;
}
