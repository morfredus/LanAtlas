#pragma once

#include "adapters/GatewayAdapter.h"

struct AdapterTestResult {
    bool ok = false;
    QString message;   // phrase lisible : ce qui a marche, ou la derniere raison de l'echec
};

// Interroge l'adaptateur avec ces identifiants sur un inventaire jetable, sans toucher
// a celui du scan. Bloquant (reseau) : a lancer dans un thread.
AdapterTestResult testAdapter(const GatewayAdapter& adapter, const Creds& creds);
