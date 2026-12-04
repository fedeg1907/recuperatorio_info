#include "mainwindow.h"
#include "ui_mainwindow.h"
#include <QTcpSocket>
#include "muParser.h"

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
{
    ui->setupUi(this);

    ui->send_pb->setEnabled(false);

    connect(ui->connect_pb, &QPushButton::clicked, this, &MainWindow::connect_to_server);
    connect(&socket, &QTcpSocket::connected, this, &MainWindow::socket_connected);
    connect(&socket, &QTcpSocket::disconnected, this, &MainWindow::connection_lost);
    connect(ui->send_pb, &QPushButton::clicked, this, &MainWindow::enviar_msj);
    connect(&socket, &QTcpSocket::readyRead, this, &MainWindow::read_data);
}

MainWindow::~MainWindow()
{
    delete ui;
}

void MainWindow::connect_to_server(){
    if(!socket.isOpen()){
        QString ip = ui->ip_le->text();
        QString port = ui->port_le->text();
        socket.connectToHost(ip,port.toInt());
        ui->connect_pb->setText("DISCONNECT");
    }else{
        socket.disconnectFromHost();
        ui->connect_pb->setText("CONNECT");
    }
}

void MainWindow::socket_connected(){
    ui->data_te->append("conectado con el servidor");
    ui->send_pb->setEnabled(true);
}

void MainWindow::connection_lost(){
    ui->data_te->append("desconectado");
    ui->send_pb->setEnabled(false);
}

QByteArray doublesToBytes(double values)
{
    const int byteCount = static_cast<int>(sizeof(double));
    QByteArray result(byteCount, Qt::Uninitialized); // Avoids zero-filling before overwrite
    if (byteCount > 0)
        std::memcpy(result.data(), &values, byteCount);
    return result;
}

void MainWindow::enviar_msj(){
    double valor = ui->msj_le->text().toDouble();
    //QString cmd = QString::number(valor);
    //QByteArray data = cmd.toUtf8();
    QByteArray data = doublesToBytes(valor);
    socket.write(data);
    ui->data_te->append("yo: " + QString::number(valor));
}

QVector<double> bytesToDoubles(QByteArray bytes)
{
    const int count = bytes.size() / static_cast<int>(sizeof(double));
    QVector<double> result(count);
    if( count > 0 )
        std::memcpy(result.data(), bytes.constData(), count * sizeof(double));
    return result;
}

void MainWindow::read_data(){
    QVector<double> t;
    QVector<double> V;
    QVector<double> I;
    QVector<double> P;

    QByteArray data = socket.readAll();
    QVector<double> msj = bytesToDoubles(data);
    int n = ui->msj_le->text().toInt();

    t.resize(n);
    V.resize(n);
    I.resize(n);
    P.resize(n);

    ui->data_te->append(QString("Vrms: %1").arg(msj[0]));
    ui->data_te->append(QString("Irms: %1").arg(msj[1]));
    ui->data_te->append(QString("Phi: %1").arg(msj[2]));
    for(int i=0 ; i<n ; i++){
        ui->data_te->append(QString("t: %1").arg(msj[3+i]));
        //ui->data_te->append("t: " + QString::number(msj[3+i]));
        t[i] = msj[3+i];
    }
    for(int i=0 ; i<n ; i++){
        ui->data_te->append(QString("V: %1").arg(msj[3+i+n]));
        //ui->data_te->append("V: " + QString::number(msj[3+i+n]));
        V[i] = msj[3+1+n];
    }
    for(int i=0 ; i<n; i++){
        ui->data_te->append(QString("I: %1").arg(msj[3+i+(2*n)]));
        //ui->data_te->append("I: " + QString::number(msj[3+i+(2*n)]));
        I[i] = msj[3+1+(2*n)];
    }
    for(int i=0 ; i<n ; i++){
        P[i] = V[i] * I[i];
    }

    mu::Parser parser;

    parser.DefineVar(L"x",V.data());
    parser.SetExpr(L"x");
    parser.Eval(V.data(),V.size());
    parser.DefineVar(L"x",I.data());
    parser.SetExpr(L"x");
    parser.Eval(I.data(),I.size());

    QColor colores[2] = {
        Qt::blue,
        Qt::red,
    };
    if(ui->plot1->graphCount() == 0){
        for(int i=0 ; i<2 ; i++){
            ui->plot1->addGraph();
            ui->plot1->graph(i)->setName(QString("Dato %1").arg(i+1));
            QPen lapiz(colores[i]);
            ui->plot1->graph(i)->setPen(lapiz);
        }
    }
    ui->plot1->legend->setVisible(true);
    ui->plot1->graph(0)->setData(t,V);
    ui->plot1->graph(1)->setData(t,I);
    ui->plot1->rescaleAxes();
    ui->plot1->replot();


    parser.DefineVar(L"x",P.data());
    parser.SetExpr(L"x");
    parser.Eval(P.data(),P.size());
    if(ui->plot2->graphCount() == 0){
        ui->plot2->addGraph();
    }
    ui->plot2->graph(0)->setData(t,P);
    ui->plot2->rescaleAxes();
    ui->plot2->replot();

    double xi = t[0];
    double xf = t[n];;
    double dx = (xf - xi) / n;
    double x;
    parser.DefineVar(L"x",&x);
    double area = 0.0;
    double area_rec = 0.0;
    double area_tr = 0.0;
    double hf = 0.0;
    double hi = 0.0;
    for(int i=0 ; i<n ; i++){
        double expr = P[i];
        QString ex = QString::number(expr);
        parser.SetExpr(ex.toStdWString());
        x = xi + dx + double(i)*dx;
        hf = std::abs(parser.Eval());
        area_rec = hf * dx;

        x = xi + double(i)*dx;
        hi = std::abs(parser.Eval());
        area_tr = (dx * (hi - hf)) / 2.0;
        area = area + area_rec + area_tr;
    }
    ui->data_te->append("Energia[Ws]: " + QString::number(area));

    parser.DefineConst(L"phi",msj[2]);
    parser.SetExpr(L"cos(phi)");
    double ener = parser.Eval();
    ener = ener * msj[0] * msj[1] * (t[n] - t[0]);
    ui->data_te->append("Energia aprox. = " + QString::number(ener));


}
