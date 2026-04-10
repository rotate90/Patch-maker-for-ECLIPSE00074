#include <QApplication>
#include <QWidget>
#include <QLabel>
#include <QPushButton>
#include <QProgressBar>
#include <QVBoxLayout>
#include <QFileDialog>
#include <QDragEnterEvent>
#include <QMimeData>
#include <QThread>
#include <QFile>
#include <QCryptographicHash>
#include <QDataStream>
#include <QPalette>
#include <QStyleFactory>
#include <QPainter>

void createPatch(QString origPath, QString modPath, QString patchPath,
                 std::function<void(int)> progressCallback)
{
    const QByteArray MAGIC = "PTCH";
    const quint8 VERSION = 1;

    const quint64 BLOCK_SIZE = 4*1024 * 1024;

    QFile origFile = QFile(origPath);
    if(!origFile.open(QIODevice::ReadOnly)){
        throw std::runtime_error(("не удалось открыть файл " + origPath).toStdString());
    }

    QFile modFile = QFile(modPath);
    if(!modFile.open(QIODevice::ReadOnly)){
        throw std::runtime_error(("не удалось открыть файл " + modPath).toStdString());
    }
    
    const quint64 TOTAL = origFile.size();
    if (TOTAL != modFile.size())
        throw std::runtime_error("файлы разных размеров");
    
    if (TOTAL == 0)
        throw std::runtime_error("файлы пустые");

    QFile patchFile = QFile(patchPath);
    if(!patchFile.open(QIODevice::WriteOnly)){
        throw std::runtime_error(("не удалось открыть файл " + patchPath).toStdString());
    }

    QDataStream out = QDataStream(&patchFile);
    out.setByteOrder(QDataStream::LittleEndian);

    out.writeRawData(MAGIC.data(), MAGIC.size());
    out << VERSION;

    QCryptographicHash hash = QCryptographicHash(QCryptographicHash::Sha256);
    const int HASH_SIZE = 32;
    const quint64 HASH_POS = patchFile.pos();
    out.writeRawData(QByteArray(HASH_SIZE,0).data(), HASH_SIZE);

    const quint64 STEP = TOTAL / 100;
    quint64 nextUpdate = STEP;

    QByteArray origBlock;
    QByteArray modBlock;

    for (quint64 offset = 0; offset < TOTAL; offset+=BLOCK_SIZE)
    {
        origBlock = origFile.read(BLOCK_SIZE);
        modBlock  = modFile.read(BLOCK_SIZE);

        const quint64 blockSize = origBlock.size();
        if ((blockSize != modBlock.size()) || ((blockSize < BLOCK_SIZE) && (offset + blockSize != TOTAL)))
            throw std::runtime_error("не удалось корректно прочитать файлы");
        
        hash.addData(origBlock);

        if (memcmp(origBlock.constData(), modBlock.constData(), blockSize) != 0)
        {
            for (quint64 i = 0; i < blockSize; i++)
            {
                if (origBlock[i] != modBlock[i])
                {
                    out << (quint64)(offset + i);
                    out << (quint8)modBlock[i];
                }
            }
        }
        if (offset > nextUpdate)
        {
            progressCallback(offset * 100 / TOTAL);
            nextUpdate = offset + STEP;
        }

    }

    patchFile.seek(HASH_POS);
    out.writeRawData(hash.result().constData(), HASH_SIZE);

    origFile.close();
    patchFile.close();
    modFile.close();
}

class DropZone : public QLabel
{
    Q_OBJECT

public:
    QString path;
    QString title;
    bool hovered = false;
    bool dragging = false;
    bool hasFile = false;

public:
    DropZone(QString title, QWidget *parent = nullptr) 
                : QLabel(parent), title(title)
    {
        QLabel::setAlignment(Qt::AlignCenter);
        QLabel::setAcceptDrops(true);

        QWidget::setAutoFillBackground(true);
        QWidget::setBackgroundRole(QPalette::Base);

        QLabel::setText(title + "\n\n(выберите файл или перетащите)");
        this->updateStyle();
    }

protected:
    void mousePressEvent(QMouseEvent *) override
    {
        QString p = QFileDialog::getOpenFileName(
            this, "Выбрать файл " + title, "", "Executable files (*.exe);;All Files (*)");

        if (!p.isEmpty())
            this->setPath(p);
    }

    void enterEvent(QEnterEvent *) override
    {
        this->hovered = true;
        this->updateStyle();
    }

    void leaveEvent(QEvent *) override
    {
        this->hovered = false;
        this->updateStyle();
    }

    void dragEnterEvent(QDragEnterEvent *event) override
    {
        if (event->mimeData()->hasUrls())
        {
            this->dragging = true;
            this->updateStyle();
            event->acceptProposedAction();
        }
    }

    void dragLeaveEvent(QDragLeaveEvent *) override
    {
        this->dragging = false;
        this->updateStyle();
    }

    void dropEvent(QDropEvent *event) override
    {
        this->dragging = false;
        this->updateStyle();
        this->setPath(event->mimeData()->urls().first().toLocalFile());
    }

private:

    void setPath(QString p)
    {
        this->path = p;
        this->hasFile = true;
        QLabel::setText(title + "\n\n" + p);
        this->updateStyle();
    }

    /*void updateStyle()
    {
        QString border;
        QString bg;

        if (this->hasFile)
            border = "border:2px dashed #60B3F2";
        else
            border = "border:2px dashed #999999";

        if (this->dragging)
            bg = "background-color: #d6e2e0";
        else if (this->hovered)
            bg = "background-color: #e4f2fa";
        else
            bg = "background-color: #f9f9f9";

        QLabel::setStyleSheet(QString(
                        "QLabel{ %1; padding:30px; font-size:14px; %2; }")
                        .arg(border)
                        .arg(bg));
    }*/

    void updateStyle()
    {
        QPalette p = palette();

        if (this->dragging)
            QWidget::setAutoFillBackground(true);
        else if (this->hovered)
            QWidget::setAutoFillBackground(true);
        else
            QWidget::setAutoFillBackground(false);

        QWidget::update();
    }

    void paintEvent(QPaintEvent *event) override
    {

        QPainter painter = QPainter(this);
        QColor bg;        
        QColor border;

        if (this->dragging)
        {
            bg = palette().color(QPalette::Highlight).darker(250);
            painter.fillRect(QWidget::rect(), bg);
        }
        else if (this->hovered)
        {
            bg = palette().color(QPalette::Highlight).darker(250);
            painter.fillRect(QWidget::rect(), bg);
        }

        if (this->hasFile)
            border = palette().color(QPalette::Highlight);
        else
            border = palette().color(QPalette::Mid).lighter(150);

        painter.setPen(QPen(border, 2, Qt::DashLine));
        painter.drawRect(QWidget::rect());
        
        QLabel::paintEvent(event);
    }
};

class PatchWorker : public QThread 
{
    Q_OBJECT

private:
    QString orig;
    QString mod;
    QString patch;

public:
    PatchWorker(QString o, QString m, QString p)
        : orig(o), mod(m), patch(p) {}

signals:
    void progress(int);
    void finished();
    void error(QString);

protected:
    void run() override
    {
        try
        {
            createPatch(orig, mod, patch, [&](int p){ emit progress(p); });
            emit this->finished();
        }
        catch (std::exception &e)
        {
            emit this->error(e.what());
        }
    }
};

class App : public QWidget
{
    Q_OBJECT

private:
    DropZone *orig;
    DropZone *mod;
    QPushButton *btn;
    QProgressBar *progress;
    QLabel *status;
    PatchWorker *worker = nullptr;
public:
    App()
    {
        setWindowTitle("Patch Maker");
        resize(600, 300);

        QVBoxLayout *layout = new QVBoxLayout;
        this->orig = new DropZone("ORIGINAL");
        this->mod = new DropZone("MODIFIED");

        layout->addWidget(orig);
        layout->addWidget(mod);

        this->btn = new QPushButton("Создать патч");
        layout->addWidget(this->btn);

        this->progress = new QProgressBar;
        this->progress->hide();
        layout->addWidget(progress);

        this->status = new QLabel("");
        layout->addWidget(status);

        QWidget::setLayout(layout);

        QObject::connect(this->btn, &QPushButton::clicked, this, &App::run); 
    }

private slots:
    void run()
    {
        this->btn->setEnabled(false);
        
        if (this->orig->path.isEmpty() || this->mod->path.isEmpty())
        {
            //this->status->setText("❌ Выберите оба файла");
            this->fail("выберите оба файла");
            return;
        }

        QString out = QFileDialog::getSaveFileName(
            this, "Сохранить как", "patch.bin", "Binary files (*.bin)");

        if (out.isEmpty())
            return;
        
        this->btn->setEnabled(false);

        this->progress->setValue(0);
        this->progress->show();
        this->status->setText("⚙ создание патча");

        this->worker = new PatchWorker(this->orig->path, this->mod->path, out);

        QObject::connect(this->worker, &PatchWorker::progress, this->progress, &QProgressBar::setValue);
        QObject::connect(this->worker, &PatchWorker::finished, this, &App::done);
        QObject::connect(this->worker, &PatchWorker::error, this, &App::fail);
        //QObject::connect(this->worker, &QThread::finished, this->worker, &QObject::deleteLater);
        //QObject::connect(this->worker, &QThread::finished, this, [this](){ this->worker = nullptr; });

        this->worker->QThread::start();
    }

    void done()
    {
        //this->progress->setValue(100);
        this->progress->hide();
        this->status->setText("✅ Патч создан");
        this->btn->setEnabled(true);
        if (this->worker)
            this->worker->QObject::deleteLater();
        this->worker = nullptr;
    }

    void fail(QString msg)
    {
        this->progress->hide();
        this->status->setText("❌ Ошибка: " + msg);
        this->btn->setEnabled(true);
        if (this->worker)
            this->worker->QObject::deleteLater();
        this->worker = nullptr;
    }
};


int main(int argc, char *argv[])
{
    QApplication app = QApplication(argc, argv);

    app.setStyle(QStyleFactory::create("Fusion"));

    App w = App();
    w.QWidget::show();

    return app.exec();
}

#include "main.moc"