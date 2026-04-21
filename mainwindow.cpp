#include "mainwindow.h"
#include "ui_mainwindow.h"

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
{
    ui->setupUi(this);
    // 1. 实例化相机
    m_camera = new HkCamera(this);

    // 2. 连接相机的图像信号与界面的刷新动作
    connect(m_camera, &HkCamera::imageReady, this, [this](const QImage &img){
        // 将 QImage 转换为 QPixmap，并缩放适应 label_camera_view 的大小
        QPixmap pixmap = QPixmap::fromImage(img).scaled(
            ui->label_camera_view->size(),
            Qt::KeepAspectRatio,
            Qt::SmoothTransformation
            );
        // 显示到界面上
        ui->label_camera_view->setPixmap(pixmap);
    });

    ui->label_optical_path->setPixmap(QPixmap("C:/WjtFiles/PhD/ResearchGroup/OptoelectronicDesignCompetition/2026/path.png"));

}

MainWindow::~MainWindow()
{
    delete ui;
}
