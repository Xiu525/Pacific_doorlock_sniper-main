#include <QApplication>
#include <QTimer>
#include "mainwindow.h"
#include <rclcpp/rclcpp.hpp>
#include <csignal>

// 全局指针，用于信号处理
static QApplication* g_app = nullptr;

static void signal_handler(int sig)
{
    (void)sig;
    if (g_app) {
        g_app->quit();
    }
}

int main(int argc, char *argv[])
{
    // 初始化 ROS2 客户端库
    rclcpp::init(argc, argv);

    QApplication a(argc, argv);
    g_app = &a;

    MainWindow w;
    w.show();

    // 安装信号处理器 (必须在 rclcpp::init 之后，覆盖 ROS2 默认的 handler)
    std::signal(SIGINT, signal_handler);
    std::signal(SIGTERM, signal_handler);

    // 使用定时器定期检查 ROS2 是否被要求关闭
    QTimer ros_timer;
    ros_timer.setInterval(100);
    QObject::connect(&ros_timer, &QTimer::timeout, [&]() {
        if (!rclcpp::ok()) {
            a.quit();
        }
    });
    ros_timer.start();

    int ret = a.exec();

    g_app = nullptr;
    // rclcpp::shutdown 在 MainWindow 析构时调用，这里也确保调用
    rclcpp::shutdown();

    return ret;
}
