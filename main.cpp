#include "mainwindow.h"
#include <QApplication>

#include "HkCamera.h" // 引入你的相机头文件


int main(int argc, char *argv[])
{
    QApplication a(argc, argv);
    MainWindow w;
    w.show();
    return a.exec();
// // 原代码start
//     return QCoreApplication::exec();
// 原代码end
}




