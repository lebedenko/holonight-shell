#pragma once

#include "ProcessEnvironment.h"

#include <QObject>

#include <functional>

void probeSession(QObject* owner, std::function<void(const SystemProcessEnvironment::Snapshot&)> complete,
                  bool fresh = false);

void runSessionQuery(QObject* owner, const QString& program, const QStringList& arguments, int timeout_ms,
                     std::function<void(bool, const QByteArray&)> complete);
