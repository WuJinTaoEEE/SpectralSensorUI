#ifndef HKCAMERA_H
#define HKCAMERA_H

#include "MvCamera.h"
#include <thread>
#include <windows.h>
#include <string>

// --- 新增 Qt 头文件 ---
#include <QObject>
#include <QImage>

// 1. 继承 public QObject
class HkCamera : public QObject {
    Q_OBJECT // 2. 必须添加 Q_OBJECT 宏，才能使用信号槽

private:
    BOOL                    m_bOpenDevice;
    BOOL                    m_bStartGrabbing;
    int                     m_nTriggerMode;
    int                     m_nTriggerSource;

    CMvCamera* m_pcMyCamera;
    MV_CC_DEVICE_INFO_LIST  m_stDevList;

    CRITICAL_SECTION        m_hSaveImageMux;
    unsigned char* m_pSaveImageBuf;
    unsigned int            m_nSaveImageBufSize;
    MV_FRAME_OUT_INFO_EX    m_stImageInfo;

    std::thread* m_pGrabThread;
    BOOL                    m_bThreadState;

    int GrabThreadProcess();

public:
    // 3. 修改构造函数，支持传入 QObject 父对象（方便自动内存管理）
    explicit HkCamera(QObject *parent = nullptr);
    ~HkCamera();
    int SaveImageAsJpg(const std::string& savePath);

    // --- 4. 新增信号，用于向主界面发送图像 ---
signals:
    void imageReady(const QImage &img);
};

#endif // HKCAMERA_H