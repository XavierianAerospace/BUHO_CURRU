#include "MobileDialog.h"

#include "QrLabel.h"
#include "WindowManager.h"

#include <QComboBox>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

MobileDialog::MobileDialog(WindowManager* windows, QWidget* parent) : QDialog(parent), m_wm(windows)
{
    setWindowTitle(tr("Vista en el celular"));
    auto* lay = new QVBoxLayout(this);
    m_status = new QLabel(this);
    m_status->setWordWrap(true);
    m_status->setMinimumWidth(360);
    lay->addWidget(m_status);
    m_qr = new QrLabel(this);
    m_qr->setMinimumSize(280, 280);
    m_qr->setAccessibleName(tr("Código QR de la vista"));
    lay->addWidget(m_qr, 1);
    m_urls = new QComboBox(this);
    m_urls->setAccessibleName(tr("Dirección"));
    m_urls->setToolTip(tr("Si el celular no abre la primera, pruebe otra dirección de este equipo"));
    connect(m_urls, &QComboBox::currentTextChanged, m_qr, &QrLabel::setText);
    lay->addWidget(m_urls);
    auto* note = new QLabel(tr("El celular debe estar en la misma red Wi-Fi. Windows puede pedir permiso en el Firewall: "
                               "acéptelo solo para redes privadas. La vista no puede cambiar nada en la aplicación; "
                               "cualquiera con este código puede verla."), this);
    note->setProperty("role", "muted");
    note->setWordWrap(true);
    lay->addWidget(note);
    m_toggle = new QPushButton(this);
    lay->addWidget(m_toggle);
    connect(m_toggle, &QPushButton::clicked, this, [this] {
        QString error;
        if (m_wm->mobileUrls().isEmpty())
            m_wm->startMobileView(&error);
        else
            m_wm->stopMobileView();
        refresh();
        if (!error.isEmpty())
            m_status->setText(tr("✖ No se pudo abrir: %1").arg(error));
    });
    refresh();
}

void MobileDialog::refresh()
{
    const QStringList urls = m_wm->mobileUrls();
    m_urls->clear();
    m_urls->addItems(urls);
    m_urls->setVisible(!urls.isEmpty());
    m_qr->setVisible(!urls.isEmpty());
    m_qr->setText(urls.value(0));
    m_status->setText(!urls.isEmpty() ? tr("Escanee el código con la cámara del celular.")
                      : m_wm->mobileRunning() ? tr("▲ Este equipo no está conectado a ninguna red local.")
                                              : tr("Muestra en el celular la fase, la altura y la última posición del cohete."));
    m_toggle->setText(m_wm->mobileRunning() ? tr("Apagar la vista") : tr("Encender la vista"));
    adjustSize();
}
