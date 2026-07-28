#include "mainwindow.h"
#include "ui_mainwindow.h"
#include <opencv2/opencv.hpp>
#include <opencv2/imgproc/imgproc.hpp>
#include <QPixmap>
#include <QComboBox>
#include <QDebug>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent), ui(new Ui::MainWindow)
{
    ui->setupUi(this);
    this->setWindowTitle("Video Display");
    last_img_time_ = rclcpp::Time(0, 0, RCL_ROS_TIME); // 初始化为 0
    // ROS节点
    node_ = rclcpp::Node::make_shared("qt_video_display");

    // 设置 QoS 为 BEST_EFFORT，匹配发布者
    rclcpp::QoS qos_best_effort(rclcpp::KeepLast(10));
    qos_best_effort.best_effort();

    qDebug() << "GUI: Subscribing to /decoded_image/shark and /decoded_image/custom";

    // 订阅 Shark UDP 解码画面
    sub_shark = node_->create_subscription<sensor_msgs::msg::Image>(
        "/decoded_image/shark", qos_best_effort,
        std::bind(&MainWindow::cb_shark, this, std::placeholders::_1));

    // 订阅自定义客户端视频
    sub_custom = node_->create_subscription<sensor_msgs::msg::Image>(
        "/decoded_image/custom", qos_best_effort,
        std::bind(&MainWindow::cb_custom, this, std::placeholders::_1));

    qDebug() << "GUI: Subscriptions created, starting spin thread";

    // ROS自旋线程
    spin_thread = std::thread([this](){
        qDebug() << "GUI: Spin thread started";
        rclcpp::spin(node_);
        qDebug() << "GUI: Spin thread exiting";
    });

    // UI刷新定时器 30ms
    connect(&refresh_timer, &QTimer::timeout, this, &MainWindow::update_display);
    refresh_timer.start(30);

    // 下拉切换绑定（使用 Qt 自动连接，匹配 on_combo_source_currentIndexChanged 命名）
}

MainWindow::~MainWindow()
{
    // rclcpp::shutdown() 在 main() 中也调用了，这里确保线程安全退出
    if (spin_thread.joinable())
        spin_thread.join();
    delete ui;
}

void MainWindow::cb_shark(const sensor_msgs::msg::Image::SharedPtr msg)
{
    static int frame_count = 0;
    if (frame_count == 0) {
        qDebug() << "GUI: First shark image received:" << msg->width << "x" << msg->height
                 << "encoding:" << QString::fromStdString(msg->encoding);
    }
    frame_count++;

    cv::Mat mat(msg->height, msg->width, CV_8UC3, const_cast<uint8_t*>(msg->data.data()));
    display_img = QImage(mat.data, mat.cols, mat.rows, mat.step, QImage::Format_RGB888).rgbSwapped();
    current_source = SOURCE_SHARK_UDP;
    // 修复: 更新接收时间戳，防止 update_display 误判超时并清空图像
    last_img_time_ = node_->now();
}

void MainWindow::cb_custom(const sensor_msgs::msg::Image::SharedPtr msg)
{
    static int frame_count = 0;
    if (frame_count == 0) {
        qDebug() << "GUI: First custom image received:" << msg->width << "x" << msg->height
                 << "encoding:" << QString::fromStdString(msg->encoding);
    }
    frame_count++;

    cv::Mat mat(msg->height, msg->width, CV_8UC3, const_cast<uint8_t*>(msg->data.data()));
    display_img = QImage(mat.data, mat.cols, mat.rows, mat.step, QImage::Format_RGB888).rgbSwapped();
    current_source = SOURCE_CUSTOM_VIDEO;
    last_img_time_ = node_->now();
}

void MainWindow::update_display()
{
    // 检查图像是否超时（超过 2 秒没收到新图，视为断流）
    rclcpp::Time now = this->node_->now();
    rclcpp::Duration elapsed = now - last_img_time_;
    if (!display_img.isNull() && last_img_time_.nanoseconds() > 0 && elapsed.seconds() > 2.0)
    {
        display_img = QImage(); // 清空图像
        ui->label_video->clear(); // 清空控件
        ui->label_video->setText("No Signal");
        return;
    }
    
    if (!display_img.isNull())
    {
        ui->label_video->setPixmap(QPixmap::fromImage(display_img.scaled(
            ui->label_video->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation)));
    }
}

void MainWindow::on_combo_source_currentIndexChanged(int idx)
{
    switch(idx)
    {
        case 0: current_source = SOURCE_SHARK_UDP; break;
        case 1: current_source = SOURCE_CUSTOM_VIDEO; break;
    }
}
