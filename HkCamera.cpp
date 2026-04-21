#include "HkCamera.h"
// #include <iostream>
#include <windows.h>

// 1. 构造函数初始化列表加上 QObject(parent)
HkCamera::HkCamera(QObject *parent)
    : QObject(parent)
    , m_bOpenDevice(FALSE)
    , m_bStartGrabbing(FALSE)
    , m_nTriggerMode(0)
    , m_nTriggerSource(0)
    , m_pcMyCamera(nullptr)
    , m_pSaveImageBuf(nullptr)
    , m_nSaveImageBufSize(0)
    , m_pGrabThread(nullptr)  // 初始化thread指针
    , m_bThreadState(FALSE)
{
    // 初始化临界区
    InitializeCriticalSection(&m_hSaveImageMux);

    memset(&m_stDevList, 0, sizeof(MV_CC_DEVICE_INFO_LIST));

    // 枚举设备逻辑（保留原有代码）
    int nRet = CMvCamera::EnumDevices(MV_GIGE_DEVICE | MV_USB_DEVICE, &m_stDevList);
    if (MV_OK != nRet)
    {
        return;
    }

    for (unsigned int i = 0; i < m_stDevList.nDeviceNum; i++)
    {
        MV_CC_DEVICE_INFO* pDeviceInfo = m_stDevList.pDeviceInfo[i];
        if (NULL == pDeviceInfo)
        {
            continue;
        }

        if (pDeviceInfo->nTLayerType == MV_USB_DEVICE)
        {
            if (strcmp("", (char*)pDeviceInfo->SpecialInfo.stUsb3VInfo.chUserDefinedName) == 0)
            {
                const char* pManufacturer = (pDeviceInfo->SpecialInfo.stUsb3VInfo.chManufacturerName &&
                    *pDeviceInfo->SpecialInfo.stUsb3VInfo.chManufacturerName)
                    ? (char*)pDeviceInfo->SpecialInfo.stUsb3VInfo.chManufacturerName
                    : "Unknown Manufacturer";

                const char* pModel = (pDeviceInfo->SpecialInfo.stUsb3VInfo.chModelName &&
                    *pDeviceInfo->SpecialInfo.stUsb3VInfo.chModelName)
                    ? (char*)pDeviceInfo->SpecialInfo.stUsb3VInfo.chModelName
                    : "Unknown Model";

                const char* pSerial = (pDeviceInfo->SpecialInfo.stUsb3VInfo.chSerialNumber &&
                    *pDeviceInfo->SpecialInfo.stUsb3VInfo.chSerialNumber)
                    ? (char*)pDeviceInfo->SpecialInfo.stUsb3VInfo.chSerialNumber
                    : "Unknown Serial";

                printf("USB设备信息：%s %s (%s)\n", pManufacturer, pModel, pSerial);
            }
        }
    }

    if (0 == m_stDevList.nDeviceNum)
    {
        printf("No device\n");
        return;
    }

    if (TRUE == m_bOpenDevice || NULL != m_pcMyCamera)
    {
        return;
    }

    int nIndex = 0;
    if (NULL == m_stDevList.pDeviceInfo[nIndex])
    {
        printf("Device does not exist\n");
        return;
    }

    m_pcMyCamera = new CMvCamera;
    if (NULL == m_pcMyCamera)
    {
        return;
    }

    nRet = m_pcMyCamera->Open(m_stDevList.pDeviceInfo[nIndex]);
    if (MV_OK != nRet)
    {
        delete m_pcMyCamera;
        m_pcMyCamera = NULL;
        printf("Open Fail\n");
        return;
    }

    m_bOpenDevice = TRUE;

    m_pcMyCamera->SetEnumValue("ExposureAuto", MV_EXPOSURE_AUTO_MODE_OFF);
    m_pcMyCamera->SetFloatValue("ExposureTime", (float)1000);

    if (FALSE == m_bOpenDevice || TRUE == m_bStartGrabbing || NULL == m_pcMyCamera)
    {
        return;
    }

    memset(&m_stImageInfo, 0, sizeof(MV_FRAME_OUT_INFO_EX));
    m_bThreadState = TRUE;

    // 方式2：更简洁的lambda方式（推荐）
    m_pGrabThread = new std::thread([this]() {
        this->GrabThreadProcess();
        });

    // 启动抓图
    nRet = m_pcMyCamera->StartGrabbing();
    if (MV_OK != nRet)
    {
        m_bThreadState = FALSE;
        // 等待线程退出
        if (m_pGrabThread && m_pGrabThread->joinable())
        {
            m_pGrabThread->join();
            delete m_pGrabThread;
            m_pGrabThread = nullptr;
        }
        printf("Start grabbing fail\n");
        return;
    }
    m_bStartGrabbing = TRUE;
}

// 析构函数：清理线程和资源
HkCamera::~HkCamera()
{
    // 停止线程
    m_bThreadState = FALSE;
    if (m_pGrabThread && m_pGrabThread->joinable())
    {
        m_pGrabThread->join();  // 等待线程退出
        delete m_pGrabThread;
        m_pGrabThread = nullptr;
    }

    // 关闭相机
    if (m_pcMyCamera)
    {
        m_pcMyCamera->Close();
        delete m_pcMyCamera;
        m_pcMyCamera = nullptr;
    }

    m_bStartGrabbing = FALSE;
    m_bOpenDevice = FALSE;

    // 释放图像缓冲区
    if (m_pSaveImageBuf)
    {
        free(m_pSaveImageBuf);
        m_pSaveImageBuf = nullptr;
    }
    m_nSaveImageBufSize = 0;

    // 删除临界区
    DeleteCriticalSection(&m_hSaveImageMux);
}

// 2. 重点修改抓图线程，加入 Qt 图像转换
int HkCamera::GrabThreadProcess()
{
    MV_FRAME_OUT stImageInfo = { 0 };
    int nRet = MV_OK;

    while (m_bThreadState)
    {
        if (!m_bStartGrabbing)
        {
            Sleep(10);
            continue;
        }

        nRet = m_pcMyCamera->GetImageBuffer(&stImageInfo, 1000);
        if (nRet == MV_OK)
        {
            // 拷贝图像
            EnterCriticalSection(&m_hSaveImageMux);
            if (NULL == m_pSaveImageBuf || stImageInfo.stFrameInfo.nFrameLen > m_nSaveImageBufSize)
            {
                if (m_pSaveImageBuf)
                {
                    free(m_pSaveImageBuf);
                    m_pSaveImageBuf = NULL;
                }

                m_pSaveImageBuf = (unsigned char*)malloc(sizeof(unsigned char) * stImageInfo.stFrameInfo.nFrameLen);
                if (m_pSaveImageBuf == NULL)
                {
                    LeaveCriticalSection(&m_hSaveImageMux);
                    return 0;
                }
                m_nSaveImageBufSize = stImageInfo.stFrameInfo.nFrameLen;
            }
            memcpy(m_pSaveImageBuf, stImageInfo.pBufAddr, stImageInfo.stFrameInfo.nFrameLen);
            memcpy(&m_stImageInfo, &(stImageInfo.stFrameInfo), sizeof(MV_FRAME_OUT_INFO_EX));

            // ================= 新增：转换为 QImage 并发送到界面 =================
            int width = stImageInfo.stFrameInfo.nWidth;
            int height = stImageInfo.stFrameInfo.nHeight;

            // 假设使用的是黑白工业相机 (Format_RGB888)
            // 如果是彩色相机，请将 Format_Grayscale8 改为 Format_RGB888
            QImage img(m_pSaveImageBuf, width, height, width, QImage::Format_Grayscale8);

            // 重要：必须使用 .copy() 进行深拷贝！
            // 因为 m_pSaveImageBuf 的内容在下一帧会被覆盖，必须给界面发送一份独立的拷贝
            emit imageReady(img.copy());
            // ====================================================================

            LeaveCriticalSection(&m_hSaveImageMux);
            m_pcMyCamera->FreeImageBuffer(&stImageInfo);
        }
        else
        {
            if (MV_TRIGGER_MODE_ON == m_nTriggerMode)
            {
                Sleep(5);
            }
        }
    }

    return MV_OK;
}

int HkCamera::SaveImageAsJpg(const std::string& savePath)
{
    MV_SAVE_IMG_TO_FILE_PARAM stSaveFileParam;
    memset(&stSaveFileParam, 0, sizeof(MV_SAVE_IMG_TO_FILE_PARAM));

    EnterCriticalSection(&m_hSaveImageMux);
    if (m_pSaveImageBuf == NULL || m_stImageInfo.enPixelType == 0)
    {
        LeaveCriticalSection(&m_hSaveImageMux); 
        printf("Save jpg fail: No valid image data\n");
        return MV_E_NODATA;
    }

    // 4. 设置JPG保存固定参数（移除其他格式分支，仅保留JPG）
    stSaveFileParam.enImageType = MV_Image_Jpeg; // 固定为JPG格式
    stSaveFileParam.enPixelType = m_stImageInfo.enPixelType; // 相机像素格式
    stSaveFileParam.nWidth = m_stImageInfo.nWidth;           // 图像宽度
    stSaveFileParam.nHeight = m_stImageInfo.nHeight;         // 图像高度
    stSaveFileParam.nDataLen = m_stImageInfo.nFrameLen;      // 图像数据长度
    stSaveFileParam.pData = m_pSaveImageBuf;                 // 图像数据缓冲区
    stSaveFileParam.iMethodValue = 0;
    stSaveFileParam.nQuality = 80;

    // 5. 设置自定义存储路径（替换原自动生成文件名逻辑）
    // 检查路径缓冲区长度，避免越界（pImagePath通常为256字节）
    if (savePath.length() >= 256)
    {
        LeaveCriticalSection(&m_hSaveImageMux);
        printf("Save jpg fail: Path too long (max 255 characters)\n");
        return MV_E_PARAMETER; // 自定义参数错误码，也可使用SDK自带错误码
    }
    strncpy_s(stSaveFileParam.pImagePath, 256, savePath.c_str(), savePath.length());

    int nRet = m_pcMyCamera->SaveImageToFile(&stSaveFileParam);
    LeaveCriticalSection(&m_hSaveImageMux);

    if (MV_OK != nRet)
    {
        printf("Save jpg fail (error code: %d)\n", nRet);
    }
    else
    {
        printf("Save jpg succeed: %s\n", savePath.c_str());
    }

    return nRet;
}