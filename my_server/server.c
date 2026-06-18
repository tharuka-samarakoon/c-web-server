#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/sendfile.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>

#define PORT 8080
#define BUFFER 4096
#define ROOT "./public"
#define ERR  "./errors"

 char *get_content_type(char *path) {
    char *ext = strrchr(path, '.');
    if (!ext) return "text/html";
    if (!strcmp(ext, ".html")) return "text/html";
    if (!strcmp(ext, ".css"))  return "text/css";
    if (!strcmp(ext, ".js"))   return "application/javascript";
    if (!strcmp(ext, ".jpg"))  return "image/jpeg";
    if (!strcmp(ext, ".png"))  return "image/png";
    return NULL;
}

void send_error(int client, int code) {
    char file[256];
    char header[512];
    char *msg;

    switch(code) {
        case 400: msg = "Bad Request"; break;
        case 404: msg = "Not Found"; break;
        case 405: msg = "Method Not Allowed"; break;
        default:  msg = "Error"; break;
    }

    snprintf(file,sizeof(file), "%s/%d.html", ERR, code);

    int fd = open(file, O_RDONLY);
    if (fd < 0) {
        char *fallback ="HTTP /1.1 404 Not Found\r\nContent-Length:9\r\n\r\nNot Found";
        send(client,fallback,strlen(fallback),0);
        return;
    }

    struct stat st;
    fstat(fd, &st);

    snprintf(header, sizeof(header),
        "HTTP/1.1 %d Error\r\n"
        "Content-Type: text/html\r\n"
        "Content-Length: %ld\r\n"
        "Connection: close\r\n\r\n",
        code, st.st_size);

    send(client, header, strlen(header), 0);
    sendfile(client, fd, NULL, st.st_size);
    close(fd);
}

int main() {                                                                                
    int server_fd = socket(AF_INET, SOCK_STREAM, 0);
    int opt = 1;
    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    struct sockaddr_in addr = {0};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(PORT);
    addr.sin_addr.s_addr = INADDR_ANY;

    if (bind(server_fd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        perror("bind");
        exit(1);
    }

    listen(server_fd, 10);
    printf("Server running → http://localhost:%d\n", PORT);

    while (1) {
        int client = accept(server_fd, NULL, NULL);
        char request[BUFFER] = {0};
        recv(client,request, BUFFER - 1, 0);

        char method[16], path[256];
        if(sscanf(request, "%15s %255s", method, path) <2){
            close(client);
            continue;
        }

        if (strcmp(method, "GET") != 0) {
            send_error(client, 405);
            close(client);
            continue;
        }

        if (strstr(path,"..")) {
            send_error(client, 400);
            close(client);
            continue;
        }

        if (strcmp(path, "/") == 0)
            strcpy(path, "/users/index.html");
        else if (path[strlen(path) - 1] == '/')
            strcat(path, "index.html");

        char full_path[512];
        snprintf(full_path, sizeof(full_path), "%s%s", ROOT, path);

        int fd = open(full_path, O_RDONLY);
        if (fd < 0) {
            send_error(client, 404);
            close(client);
            continue;
        }

        struct stat st;
        fstat(fd, &st);

        char header[256];
        snprintf(header, sizeof(header),
            "HTTP/1.1 200 OK\r\n"
            "Content-Type: %s\r\n"
            "Content-Length: %ld\r\n"
            "Connection: close\r\n\r\n",
            get_content_type(full_path), st.st_size);

        send(client, header, strlen(header), 0);
        sendfile(client, fd, NULL, st.st_size);

        close(fd);
        close(client);
    }
    return 0;
}
