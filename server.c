
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>

#define PORT 8080
#define MAX 100

typedef struct {
    int number;
    char name[60];
    char service[60];
} Customer;

Customer queue[MAX];
Customer history[MAX];

int front = 0, rear = -1, count = 0;
int historyCount = 0;
int nextToken = 101;

char serving[20] = "None";
char lastCalled[20] = "None";

void getValue(char *body, char *key, char *output) {
    char search[80];
    sprintf(search, "\"%s\"", key);
    output[0] = '\0';

    char *p = strstr(body, search);
    if (p && (p = strchr(p, ':')) && (p = strchr(p, '"'))) {
        p++;
        char *end = strchr(p, '"');

        if (end) {
            int len = end - p;
            if (len > 59) len = 59;
            strncpy(output, p, len);
            output[len] = '\0';
        }
    }
}

void enqueue(char *name, char *service) {
    if (count == MAX) return;

    rear = (rear + 1) % MAX;

    queue[rear].number = nextToken++;
    strcpy(queue[rear].name, name);
    strcpy(queue[rear].service, service);
    count++;

    FILE *fp = fopen("tokens.csv", "a");
    if (fp) {
        fprintf(fp, "%d,%s,%s,Waiting\n",
                queue[rear].number, name, service);
        fclose(fp);
    }
}

int dequeue() {
    if (count == 0) {
        strcpy(serving, "None");
        return 0;
    }

    Customer served = queue[front];

    sprintf(lastCalled, "A%d", served.number);

    if (historyCount < MAX)
        history[historyCount++] = served;

    FILE *fp = fopen("served.csv", "a");
    if (fp) {
        fprintf(fp, "%d,%s,%s\n",
                served.number, served.name, served.service);
        fclose(fp);
    }

    front = (front + 1) % MAX;
    count--;

    if (count == 0)
        strcpy(serving, "None");
    else
        strcpy(serving, lastCalled);

    printf("Called: %s - %s | Waiting: %d | Now Serving: %s\n",
           lastCalled, served.name, count, serving);

    return 1;
}

int cancelToken(int number) {
    Customer temp[MAX];
    int newCount = 0;
    int found = 0;

    for (int i = 0; i < count; i++) {
        int index = (front + i) % MAX;

        if (queue[index].number == number)
            found = 1;
        else
            temp[newCount++] = queue[index];
    }

    if (!found) return 0;

    front = 0;
    rear = newCount - 1;
    count = newCount;

    for (int i = 0; i < count; i++)
        queue[i] = temp[i];

    return 1;
}

void getState(char *output) {
    int pos = 0;

    pos += sprintf(output + pos,
        "{\"serving\":\"%s\",\"count\":%d,\"waiting\":[",
        serving, count);

    for (int i = 0; i < count; i++) {
        int index = (front + i) % MAX;

        pos += sprintf(output + pos,
            "%s{\"token\":\"A%d\",\"name\":\"%s\",\"service\":\"%s\"}",
            i ? "," : "",
            queue[index].number,
            queue[index].name,
            queue[index].service);
    }

    sprintf(output + pos, "]}");
}

void getHistory(char *output) {
    int pos = 0;

    pos += sprintf(output + pos, "{\"history\":[");

    for (int i = 0; i < historyCount; i++) {
        pos += sprintf(output + pos,
            "%s{\"token\":\"A%d\",\"name\":\"%s\",\"service\":\"%s\",\"status\":\"Served\"}",
            i ? "," : "",
            history[i].number,
            history[i].name,
            history[i].service);
    }

    sprintf(output + pos, "]}");
}

void loadHistory() {
    FILE *fp = fopen("served.csv", "r");
    if (!fp) return;

    char line[256];
    int number;
    char name[60], service[60];

    while (fgets(line, sizeof(line), fp)) {
        if (sscanf(line, "%d,%59[^,],%59[^\r\n]",
                   &number, name, service) == 3) {
            if (historyCount < MAX) {
                history[historyCount].number = number;
                strcpy(history[historyCount].name, name);
                strcpy(history[historyCount].service, service);
                historyCount++;
            }
        }
    }

    fclose(fp);
}

void loadNextToken() {
    FILE *fp = fopen("tokens.csv", "r");
    if (!fp) return;

    char line[256];
    int number;

    while (fgets(line, sizeof(line), fp)) {
        if (sscanf(line, "%d", &number) == 1 &&
            number >= nextToken)
            nextToken = number + 1;
    }

    fclose(fp);
}

void respond(int client, char *type, char *body) {
    char header[512];
    int len = strlen(body);

    sprintf(header,
        "HTTP/1.1 200 OK\r\n"
        "Content-Type: %s\r\n"
        "Content-Length: %d\r\n"
        "Access-Control-Allow-Origin: *\r\n"
        "Access-Control-Allow-Methods: GET, POST, OPTIONS\r\n"
        "Access-Control-Allow-Headers: Content-Type\r\n"
        "Connection: close\r\n\r\n",
        type, len);

    send(client, header, strlen(header), 0);
    send(client, body, len, 0);
}

void serveFile(int client, char *path) {
    char filename[100];

    if (strcmp(path, "/") == 0)
        strcpy(filename, "public/index.html");
    else if (strcmp(path, "/style.css") == 0)
        strcpy(filename, "public/style.css");
    else if (strcmp(path, "/script.js") == 0)
        strcpy(filename, "public/script.js");
    else {
        respond(client, "text/plain", "404 Not Found");
        return;
    }

    FILE *fp = fopen(filename, "rb");

    if (!fp) {
        respond(client, "text/plain", "File not found");
        return;
    }

    char content[20000];
    int size = fread(content, 1, sizeof(content) - 1, fp);
    content[size] = '\0';
    fclose(fp);

    char header[512];

    char *type = strstr(filename, ".css") ? "text/css" :
                 strstr(filename, ".js") ? "application/javascript" :
                 "text/html";

    sprintf(header,
        "HTTP/1.1 200 OK\r\n"
        "Content-Type: %s\r\n"
        "Content-Length: %d\r\n"
        "Connection: close\r\n\r\n",
        type, size);

    send(client, header, strlen(header), 0);
    send(client, content, size, 0);
}

void handleRequest(int client) {
    char request[20000] = {0};

    int bytes = recv(client, request, sizeof(request) - 1, 0);
    if (bytes <= 0) return;

    char method[10], path[100];
    sscanf(request, "%9s %99s", method, path);

    char *body = strstr(request, "\r\n\r\n");
    body = body ? body + 4 : "";

    char response[30000] = {0};

    if (strcmp(method, "OPTIONS") == 0) {
        respond(client, "text/plain", "");
    }
    else if (strcmp(path, "/api/state") == 0) {
        getState(response);
        respond(client, "application/json", response);
    }
    else if (strcmp(path, "/api/history") == 0) {
        getHistory(response);
        respond(client, "application/json", response);
    }
    else if (strcmp(path, "/api/token") == 0 &&
             strcmp(method, "POST") == 0) {
        char name[60], service[60];

        getValue(body, "name", name);
        getValue(body, "service", service);

        if (!strlen(name) || !strlen(service)) {
            respond(client, "application/json",
                    "{\"error\":\"Enter name and service\"}");
        }
        else if (count == MAX) {
            respond(client, "application/json",
                    "{\"error\":\"Queue is full\"}");
        }
        else {
            int token = nextToken;
            enqueue(name, service);

            sprintf(response,
                    "{\"success\":true,\"token\":\"A%d\"}", token);

            respond(client, "application/json", response);
        }
    }
    else if (strcmp(path, "/api/next") == 0 &&
             strcmp(method, "POST") == 0) {
        if (!dequeue()) {
            strcpy(serving, "None");
            respond(client, "application/json",
                    "{\"error\":\"No customers waiting\",\"serving\":\"None\"}");
        }
        else {
            sprintf(response,
                    "{\"success\":true,\"called\":\"%s\",\"serving\":\"%s\"}",
                    lastCalled, serving);
            respond(client, "application/json", response);
        }
    }
    else if (strcmp(path, "/api/cancel") == 0 &&
             strcmp(method, "POST") == 0) {
        char token[60];
        getValue(body, "token", token);

        int number = 0;

        if (sscanf(token, "A%d", &number) == 1 &&
            cancelToken(number)) {
            respond(client, "application/json",
                    "{\"success\":true}");
        }
        else {
            respond(client, "application/json",
                    "{\"error\":\"Token not found\"}");
        }
    }
    else {
        serveFile(client, path);
    }
}

int main() {
    int server, client;
    struct sockaddr_in address;

    loadHistory();
    loadNextToken();

    server = socket(AF_INET, SOCK_STREAM, 0);

    if (server < 0) {
        perror("Socket error");
        return 1;
    }

    int opt = 1;
    setsockopt(server, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    address.sin_family = AF_INET;
    address.sin_addr.s_addr = INADDR_ANY;
    address.sin_port = htons(PORT);

    if (bind(server, (struct sockaddr *)&address, sizeof(address)) < 0) {
        perror("Bind error");
        close(server);
        return 1;
    }

    if (listen(server, 10) < 0) {
        perror("Listen error");
        close(server);
        return 1;
    }

    printf("\n=================================\n");
    printf(" BANK TOKEN MANAGEMENT SYSTEM\n");
    printf("=================================\n");
    printf("C Backend running on port %d\n", PORT);
    printf("Served history loaded: %d\n", historyCount);
    printf("Next token number: A%d\n", nextToken);
    printf("Waiting for browser requests...\n\n");

    while (1) {
        client = accept(server, NULL, NULL);

        if (client >= 0) {
            handleRequest(client);
            close(client);
        }
    }

    close(server);
    return 0;
}
