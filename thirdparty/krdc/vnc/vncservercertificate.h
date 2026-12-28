/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>

    SPDX-License-Identifier: GPL-2.0-or-later
*/

#ifndef VNCSERVERCERTIFICATE_H
#define VNCSERVERCERTIFICATE_H

#include <QByteArray>
#include <QByteArrayList>
#include <QString>

/** Server certificates that the user accepts. libvncclient can only trust those of a file. */
namespace VncServerCertificate
{
/** In DER format: the certificate of the server, then any others it sent. */
using Chain = QByteArrayList;

enum class Validity {
    Valid,
    Expired,
    NotYetValid,
};

/** What the server sent. @p tlsSession is the one of libvncclient, which must use GnuTLS. */
Chain received(void *tlsSession);

/** To show to the user. */
QString describe(const Chain &chain);
/** SHA-256, in hexadecimal with colons. */
QString fingerprint(const QByteArray &certificate);

Validity validity(const QByteArray &certificate);

/** Whether libvncclient accepts @p certificate for the server @p name. */
bool isIssuedFor(const QByteArray &certificate, const QString &name);

/** A name that isIssuedFor() accepts, empty if there is none. */
QString issuedName(const QByteArray &certificate);

QByteArray toPem(const Chain &chain);

/** Where the certificate that the user accepted for good is, if there is one. */
QString rememberedFile(const QString &host, int port);
/** Empty if the file is missing or not valid. */
Chain read(const QString &fileName);
bool write(const QString &fileName, const Chain &chain);
}

#endif
