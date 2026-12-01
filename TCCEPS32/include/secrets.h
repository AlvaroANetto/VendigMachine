// Copie este arquivo para include/secrets.h e preencha.
// Adicione "include/secrets.h" ao .gitignore para nao subir a senha ao GitHub.
#ifndef SECRETS_H
#define SECRETS_H

#define WIFI_SSID     "2.4GHz ALVARO"
#define WIFI_PASSWORD "ALVARO2008"

// Token que o Python envia no cabecalho X-Token. Deixe "" para desativar.
#define API_TOKEN ""

// Opcional: IP fixo (evita o IP mudar e o Python perder o ESP32).
// Descomente e preencha com os dados da sua rede.
// #define USAR_IP_FIXO
// #define IP_FIXO    10, 110, 22, 50
// #define IP_GATEWAY 10, 110, 22, 1
// #define IP_MASCARA 255, 255, 255, 0
// #define IP_DNS     8, 8, 8, 8

#endif