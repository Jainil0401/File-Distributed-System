/*
 * ====================================================================
 *                 DISTRIBUTED FILE SYSTEM - SERVER S1
 *                        (MAIN COORDINATOR)
 * ====================================================================
 * Authors: Jainil Patel (110190585)
 * 
 * Description: This is the main coordinator server (S1) that handles 
 *              client requests and routes files to appropriate storage 
 *              servers based on file extensions.
 * ====================================================================
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <sys/wait.h>
#include <dirent.h>
#include <sys/stat.h>

#define PORT 5000
#define S2_PORT 5001
#define S3_PORT 5002
#define S4_PORT 5003
#define BUFFER_SIZE 4096


// Connect to other servers
int connectToServer(int port)
{
    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0)
        return -1;

    struct sockaddr_in server;
    server.sin_family = AF_INET;
    server.sin_port = htons(port);
    server.sin_addr.s_addr = inet_addr("127.0.0.1");

    if (connect(sock, (struct sockaddr *)&server, sizeof(server)) < 0)
    {
        close(sock);
        return -1;
    }
    return sock;
}

// Creating directories recursively
void createDirectory(char *path)
{
    char cmd[512];
    snprintf(cmd, sizeof(cmd), "mkdir -p \"%s\"", path);
    system(cmd);
    printf("S1: Created directory %s\n", path);
}

// Getting file extension
char *getExtension(char *filename)
{
    char *ext = strrchr(filename, '.');
    return ext ? ext : "";
}

// Sending file to other servers
void sendFileToServer(int sock, char *filepath, char *destPath, char *filename)
{
    FILE *file = fopen(filepath, "rb");
    if (!file)
    {
        printf("S1: Cannot open file %s\n", filepath);
        return;
    }

    printf("S1: Sending to server - destPath: '%s', filename: '%s'\n", destPath, filename);

    // Send STORE command first (10 bytes to match command buffer)
    char command[10] = "STORE";
    write(sock, command, sizeof(command));

    // Send destination path
    write(sock, destPath, strlen(destPath) + 1);

    // Send filename
    write(sock, filename, strlen(filename) + 1);

    // Calculating and sending file size
    fseek(file, 0, SEEK_END);
    long size = ftell(file);
    fseek(file, 0, SEEK_SET);
    write(sock, &size, sizeof(size));

    // Sending file content in chunks
    char buffer[BUFFER_SIZE];
    long sent = 0;
    while (sent < size)
    {
        int bytes = fread(buffer, 1, BUFFER_SIZE, file);
        if (bytes > 0)
        {
            int written = write(sock, buffer, bytes);
            if (written > 0)
            {
                sent += written;
            }
        }
    }
    fclose(file);
    printf("S1: Successfully sent %s to appropriate server (%ld bytes)\n", filename, size);
}

// Receiving file from client
void receiveFile(int client, char *filepath)
{
    long size;
    read(client, &size, sizeof(size));

    if (size <= 0)
        return;

    FILE *file = fopen(filepath, "wb");
    if (!file)
    {
        printf("S1: Cannot create file %s\n", filepath);
        return;
    }

    char buffer[BUFFER_SIZE];
    long received = 0;
    while (received < size)
    {
        int bytes = read(client, buffer, BUFFER_SIZE);
        if (bytes > 0)
        {
            // Writing received data to file
            fwrite(buffer, 1, bytes, file);
            received += bytes;
        }
    }
    // Closing file and reporting success
    fclose(file);
    printf("S1: Received file %s (%ld bytes)\n", filepath, size);
}

// Sending file to client
void sendFileToClient(int client, char *filepath)
{
    printf("S1: Sending file to client: %s\n", filepath);
    // Opening file for reading
    FILE *file = fopen(filepath, "rb");
    if (!file)
    {
        // Sending zero size for file not found
        long size = 0;
        write(client, &size, sizeof(size));
        printf("S1: File not found: %s\n", filepath);
        return;
    }

    fseek(file, 0, SEEK_END);
    long size = ftell(file);
    fseek(file, 0, SEEK_SET);
    write(client, &size, sizeof(size));

    char buffer[BUFFER_SIZE];
    while (!feof(file))
    {
        int bytes = fread(buffer, 1, BUFFER_SIZE, file);
        if (bytes > 0)
        {
            write(client, buffer, bytes);
        }
    }
    fclose(file);
    printf("S1: Sent file %s to client (%ld bytes)\n", filepath, size);
}

// Request file from other servers and forward to client
void requestFileFromServer(int port, char *serverPath, int client)
{
    printf("S1: DEBUG - Starting requestFileFromServer for port %d, path: '%s'\n", port, serverPath);

    int sock = connectToServer(port);
    if (sock < 0)
    {
        long size = 0;
        write(client, &size, sizeof(size));
        printf("S1: Cannot connect to server on port %d\n", port);
        return;
    }

    printf("S1: DEBUG - Connected to server on port %d\n", port);

    // Send GET command with proper synchronization
    char command[10] = "GET";
    int cmd_sent = write(sock, command, sizeof(command));
    printf("S1: DEBUG - Sent GET command (%d bytes) to S%d\n", cmd_sent, port - 8079);

    // Add delay to ensure command is processed
    usleep(150000); // 0.15 second delay

    // Send the server path with length information for better reliability
    int path_len = strlen(serverPath);
    printf("S1: DEBUG - About to send path: '%s' (length: %d) to S%d\n", serverPath, path_len, port - 8079);

    int path_sent = write(sock, serverPath, path_len + 1); // +1 for null terminator
    printf("S1: DEBUG - Sent path (%d bytes) to S%d: '%s'\n", path_sent, port - 8079, serverPath);

    // Add delay to ensure path is fully received and processed
    usleep(150000); // 0.15 second delay

    // Forward response to client
    long size;
    printf("S1: DEBUG - Reading file size from S%d\n", port - 8079);

    int size_read = read(sock, &size, sizeof(size));
    if (size_read != sizeof(size))
    {
        printf("S1: ERROR - Failed to read complete size from S%d (read %d bytes)\n", port - 8079, size_read);
        long zero_size = 0;
        write(client, &zero_size, sizeof(zero_size));
        close(sock);
        return;
    }

    printf("S1: DEBUG - Received file size: %ld from S%d\n", size, port - 8079);

    // Add small delay before forwarding size to client
    usleep(50000); // 0.05 second delay

    write(client, &size, sizeof(size));
    printf("S1: DEBUG - Forwarded size %ld to client\n", size);

    if (size > 0)
    {
        char buffer[BUFFER_SIZE];
        long transferred = 0;
        printf("S1: DEBUG - Starting to transfer %ld bytes from S%d to client\n", size, port - 8079);

        while (transferred < size)
        {
            int bytes = read(sock, buffer, BUFFER_SIZE);
            if (bytes > 0)
            {
                int written = write(client, buffer, bytes);
                if (written > 0)
                {
                    transferred += written;
                }
                else
                {
                    printf("S1: ERROR - Failed to write to client\n");
                    break;
                }
            }
            else
            {
                printf("S1: ERROR - Failed to read from S%d\n", port - 8079);
                break;
            }
        }
        printf("S1: Forwarded file from S%d to client (%ld bytes)\n", port - 8079, size);
    }
    else
    {
        printf("S1: No file data to transfer (size = %ld)\n", size);
    }

    close(sock);
    printf("S1: DEBUG - Connection to S%d closed\n", port - 8079);
}

// Get file list from other servers
void getFileListFromServer(int port, char *dirPath, char *response, int *pos)
{
    int sock = connectToServer(port);
    if (sock < 0)
    {
        return;
    }

    write(sock, "LIST", 5);
    printf("S1: dirpath: '%s'\n", dirPath);
    write(sock, dirPath, strlen(dirPath) + 1);

    char serverResponse[BUFFER_SIZE];
    int bytes = read(sock, serverResponse, BUFFER_SIZE - 1);
    printf("server response: %s\n", serverResponse);
    fflush(stdout);
    if (bytes > 0)
    {
        serverResponse[bytes] = '\0';
        *pos += sprintf(response + *pos, "%s", serverResponse);
    }
    close(sock);
}

// Process client requests
void prcclient(int client)
{
    char buffer[BUFFER_SIZE];

    printf("S1: Client handler started\n");
    fflush(stdout);

    while (1)
    {
        printf("S1: Waiting for command...\n");
        fflush(stdout);

        int bytes = read(client, buffer, BUFFER_SIZE - 1);
        printf("S1: Read %d bytes from client\n", bytes);
        fflush(stdout);

        if (bytes <= 0)
        {
            printf("S1: Client disconnected or read error\n");
            fflush(stdout);
            break;
        }

        buffer[bytes] = '\0';
        printf("S1: Received command: '%s'\n", buffer);
        fflush(stdout);

        if (strcmp(buffer, "uploadf") == 0)
        {
            printf("S1: Processing uploadf command...\n");
            fflush(stdout);

            int fileCount;
            char destPath[256], realPath[512];

            printf("S1: About to read fileCount...\n");
            fflush(stdout);

            int bytes_read = read(client, &fileCount, sizeof(fileCount));
            printf("S1: Read %d bytes for fileCount, value: %d\n", bytes_read, fileCount);
            fflush(stdout);

            if (bytes_read <= 0)
            {
                printf("S1: Failed to read fileCount\n");
                fflush(stdout);
                break;
            }

            printf("S1: Uploading %d files\n", fileCount);
            // Read null-terminated string instead of fixed 256 bytes
            int pos = 0;
            while (pos < sizeof(destPath) - 1)
            {
                if (read(client, &destPath[pos], 1) <= 0)
                    break;
                if (destPath[pos] == '\0')
                    break;
                pos++;
            }
            destPath[pos] = '\0';
            printf("S1: Uploading %d files to %s\n", fileCount, destPath);
            printf("S1: HOME environment variable: '%s'\n", "/home/siddhapo");

            for (int i = 0; i < fileCount; i++)
            {
                char filename[256];
                long filesize;

                // Receive filename
                int pos = 0;
                while (pos < sizeof(filename) - 1)
                {
                    if (read(client, &filename[pos], 1) <= 0)
                        break;
                    if (filename[pos] == '\0')
                        break;
                    pos++;
                }
                filename[pos] = '\0';
                read(client, &filesize, sizeof(filesize));

                char *ext = getExtension(filename);
                int targetPort = 0;
                char targetPath[512];

                // Determine target server
                if (strcmp(ext, ".c") == 0)
                {
                    // Store .c files locally
                    if (strncmp(destPath, "/home/siddhapoS1", 3) == 0)
                    {
                        snprintf(targetPath, sizeof(targetPath), "%s/S1%s", "/home/siddhapo", destPath + 3);
                    }
                    else
                    {
                        snprintf(targetPath, sizeof(targetPath), "%s/S1/%s", "/home/siddhapo", destPath);
                    }
                    createDirectory(targetPath);

                    char localPath[512];
                    snprintf(localPath, sizeof(localPath), "%s/%s", targetPath, filename);
                    FILE *file = fopen(localPath, "wb");
                    if (file)
                    {
                        char buffer[BUFFER_SIZE];
                        long received = 0;
                        while (received < filesize)
                        {
                            int bytes = read(client, buffer, (filesize - received > BUFFER_SIZE) ? BUFFER_SIZE : (filesize - received));
                            if (bytes > 0)
                            {
                                fwrite(buffer, 1, bytes, file);
                                received += bytes;
                            }
                        }
                        fclose(file);
                        printf("S1: Stored .c file locally: %s (%ld bytes)\n", filename, filesize);
                    }
                }
                else
                {
                    // Forward to appropriate server
                    if (strcmp(ext, ".pdf") == 0)
                        targetPort = S2_PORT;
                    else if (strcmp(ext, ".txt") == 0)
                        targetPort = S3_PORT;
                    else if (strcmp(ext, ".zip") == 0)
                        targetPort = S4_PORT;

                    printf("target port: %d\n", targetPort);
                    if (targetPort > 0)
                    {
                        snprintf(targetPath, sizeof(targetPath), "%s/S%d%s", "/home/siddhapo", targetPort - 8079, destPath + 3);

                        int sock = connectToServer(targetPort);
                        if (sock >= 0)
                        {
                            // Send STORE command and file info
                            char command[10] = "STORE";
                            write(sock, command, sizeof(command));
                            write(sock, targetPath, strlen(targetPath) + 1);
                            write(sock, filename, strlen(filename) + 1);
                            write(sock, &filesize, sizeof(filesize));

                            // Forward file data directly
                            char buffer[BUFFER_SIZE];
                            long forwarded = 0;
                            while (forwarded < filesize)
                            {
                                int bytes = read(client, buffer, (filesize - forwarded > BUFFER_SIZE) ? BUFFER_SIZE : (filesize - forwarded));
                                if (bytes > 0)
                                {
                                    write(sock, buffer, bytes);
                                    forwarded += bytes;
                                }
                            }
                            close(sock);
                            printf("S1: Forwarded %s to S%d (%ld bytes)\n", filename, targetPort - 8079, filesize);
                        }
                    }
                }
            }
            write(client, "Files uploaded successfully", 27);
        }
        else if (strcmp(buffer, "downlf") == 0)
        {
            int fileCount;
            printf("S1: Downloading files command received\n");
            read(client, &fileCount, sizeof(fileCount));
            printf("S1: Downloading %d files\n", fileCount);
            for (int i = 0; i < fileCount; i++)
            {
                printf("S1: Receiving file %d of %d\n", i + 1, fileCount);
                char filepath[256];
                // Read null-terminated string
                int pos = 0;
                while (pos < sizeof(filepath) - 1)
                {
                    if (read(client, &filepath[pos], 1) <= 0)
                        break;
                    if (filepath[pos] == '\0')
                        break;
                    pos++;
                }
                filepath[pos] = '\0';

                char *filename = strrchr(filepath, '/');
                filename = filename ? filename + 1 : filepath;
                char *ext = getExtension(filename);

                if (strcmp(ext, ".c") == 0)
                {
                    char localPath[512];
                    snprintf(localPath, sizeof(localPath), "%s/S1%s",
                             "/home/siddhapo", filepath + 3);
                    sendFileToClient(client, localPath);
                }
                else if (strcmp(ext, ".pdf") == 0)
                {
                    char serverPath[512];
                    snprintf(serverPath, sizeof(serverPath), "%s/S2%s",
                             "/home/siddhapo", filepath + 3);
                    printf("S1: Constructed PDF serverPath: '%s'\n", serverPath);
                    printf("S1: /home/siddhapo: '%s', filepath+3: '%s'\n", "/home/siddhapo", filepath + 3);
                    requestFileFromServer(S2_PORT, serverPath, client);
                }
                else if (strcmp(ext, ".txt") == 0)
                {
                    char serverPath[512];
                    snprintf(serverPath, sizeof(serverPath), "%s/S3%s",
                             "/home/siddhapo", filepath + 3);
                    printf("S1: Constructed TXT serverPath: '%s'\n", serverPath);
                    requestFileFromServer(S3_PORT, serverPath, client);
                }
                else if (strcmp(ext, ".zip") == 0)
                {
                    char serverPath[512];
                    snprintf(serverPath, sizeof(serverPath), "%s/S4%s",
                             "/home/siddhapo", filepath + 3);
                    printf("S1: Constructed ZIP serverPath: '%s'\n", serverPath);
                    requestFileFromServer(S4_PORT, serverPath, client);
                }
                else
                {
                    // Handle unsupported file extension
                    printf("S1: Error - Unsupported file extension '%s' for file '%s'\n", ext, filename);
                    printf("S1: Wrong file path given - only .c, .pdf, .txt, .zip files are supported\n");
                    long size = 0;
                    write(client, &size, sizeof(size)); // Send 0 size to indicate file not found
                }
            }
        }
        else if (strcmp(buffer, "removef") == 0)
        {
            int fileCount;
            read(client, &fileCount, sizeof(fileCount));

            for (int i = 0; i < fileCount; i++)
            {
                char filepath[256];
                // Read null-terminated string
                int pos = 0;
                while (pos < sizeof(filepath) - 1)
                {
                    if (read(client, &filepath[pos], 1) <= 0)
                        break;
                    if (filepath[pos] == '\0')
                        break;
                    pos++;
                }
                filepath[pos] = '\0';

                char *filename = strrchr(filepath, '/');
                filename = filename ? filename + 1 : filepath;
                char *ext = getExtension(filename);

                if (strcmp(ext, ".c") == 0)
                {
                    char localPath[512];
                    snprintf(localPath, sizeof(localPath), "%s/S1%s",
                             "/home/siddhapo", filepath + 3);
                    if (unlink(localPath) == 0)
                    {
                        printf("S1: Deleted .c file: %s\n", filename);
                    }
                }
                else
                {
                    int targetPort = 0;
                    char serverPath[512];

                    if (strcmp(ext, ".pdf") == 0)
                    {
                        targetPort = S2_PORT;
                        snprintf(serverPath, sizeof(serverPath), "%s/S2%s",
                                 "/home/siddhapo", filepath + 3);
                    }
                    else if (strcmp(ext, ".txt") == 0)
                    {
                        targetPort = S3_PORT;
                        snprintf(serverPath, sizeof(serverPath), "%s/S3%s",
                                 "/home/siddhapo", filepath + 3);
                    }
                    else if (strcmp(ext, ".zip") == 0)
                    {
                        targetPort = S4_PORT;
                        snprintf(serverPath, sizeof(serverPath), "%s/S4%s",
                                 "/home/siddhapo", filepath + 3);
                    }

                    if (targetPort > 0)
                    {
                        int sock = connectToServer(targetPort);
                        if (sock >= 0)
                        {
                            write(sock, "DELETE", 7);
                            write(sock, serverPath, strlen(serverPath) + 1);
                            close(sock);
                            printf("S1: Sent delete request to S%d for %s\n", targetPort - 8079, filename);
                        }
                    }
                    else
                    {
                        printf("S1: Error - Unsupported file extension '%s' for deletion of file '%s'\n", ext, filename);
                        printf("S1: Wrong file path given - only .c, .pdf, .txt, .zip files can be deleted\n");
                    }
                }
            }
            write(client, "Files deleted successfully", 26);
        }
        else if (strcmp(buffer, "downltar") == 0)
        {
            char type[10];
            // Read null-terminated string
            int pos = 0;
            while (pos < sizeof(type) - 1)
            {
                if (read(client, &type[pos], 1) <= 0)
                    break;
                if (type[pos] == '\0')
                    break;
                pos++;
            }
            type[pos] = '\0';

            if (strcmp(type, ".c") == 0)
            {
                char cmd[512];
                snprintf(cmd, sizeof(cmd), "cd %s/S1 && find . -name '*.c' -print0 | tar --null -cf cfiles.tar --files-from=-",
                         "/home/siddhapo");
                system(cmd);

                char tarpath[512];
                snprintf(tarpath, sizeof(tarpath), "%s/S1/cfiles.tar",
                         "/home/siddhapo");
                sendFileToClient(client, tarpath);
                unlink(tarpath);
            }
            else if (strcmp(type, ".pdf") == 0)
            {
                int sock = connectToServer(S2_PORT);
                if (sock >= 0)
                {
                    write(sock, "TAR", 4);
                    write(sock, type, strlen(type) + 1);

                    long size;
                    read(sock, &size, sizeof(size));
                    write(client, &size, sizeof(size));

                    if (size > 0)
                    {
                        char buffer[BUFFER_SIZE];
                        long transferred = 0;
                        while (transferred < size)
                        {
                            int bytes = read(sock, buffer, BUFFER_SIZE);
                            if (bytes > 0)
                            {
                                write(client, buffer, bytes);
                                transferred += bytes;
                            }
                        }
                    }
                    close(sock);
                }
            }
            else if (strcmp(type, ".txt") == 0)
            {
                printf("S1: DEBUG - Received TAR request for type: %s\n", type);
                int sock = connectToServer(S3_PORT);
                if (sock >= 0)
                {
                    write(sock, "TAR", 4);
                    usleep(100000); // 0.1 second delay

                    write(sock, type, strlen(type) + 1);

                    usleep(100000); // 0.1 second delay
                    long size;
                    read(sock, &size, sizeof(size));
                    write(client, &size, sizeof(size));

                    if (size > 0)
                    {
                        char buffer[BUFFER_SIZE];
                        long transferred = 0;
                        while (transferred < size)
                        {
                            int bytes = read(sock, buffer, BUFFER_SIZE);
                            if (bytes > 0)
                            {
                                write(client, buffer, bytes);
                                transferred += bytes;
                            }
                        }
                    }
                    close(sock);
                }
            }
        }
        else if (strcmp(buffer, "dispfnames") == 0)
        {
            printf("S1: Processing dispfnames command...\n");
            char pathname[256];
            // Read null-terminated string
            int pos = 0;
            while (pos < sizeof(pathname) - 1)
            {
                if (read(client, &pathname[pos], 1) <= 0)
                    break;
                if (pathname[pos] == '\0')
                    break;
                pos++;
            }
            pathname[pos] = '\0';

            char response[BUFFER_SIZE] = "";
            int responsePos = 0;

            // Get ALL files from S1 locally (not just .c files)
            char localPath[512];
            snprintf(localPath, sizeof(localPath), "%s/S1%s",
                     "/home/siddhapo", pathname + 3);

            DIR *dir = opendir(localPath);
            if (dir)
            {
                struct dirent *entry;
                while ((entry = readdir(dir)))
                {
                    if (entry->d_name[0] != '.')
                    {
                        // Check if it's a regular file by trying to stat it
                        char fullPath[768];
                        snprintf(fullPath, sizeof(fullPath), "%s/%s", localPath, entry->d_name);
                        struct stat fileStat;
                        if (stat(fullPath, &fileStat) == 0 && S_ISREG(fileStat.st_mode))
                        {
                            responsePos += sprintf(response + responsePos, "%s\n", entry->d_name);
                        }
                    }
                }
                closedir(dir);
            }

            // Get files from S2 server
            char serverPath[512];
            snprintf(serverPath, sizeof(serverPath), "%s/S2%s",
                     "/home/siddhapo", pathname + 3);
            getFileListFromServer(S2_PORT, serverPath, response, &responsePos);

            // Get files from S3 server
            snprintf(serverPath, sizeof(serverPath), "%s/S3%s",
                     "/home/siddhapo", pathname + 3);
            getFileListFromServer(S3_PORT, serverPath, response, &responsePos);

            // Get files from S4 server
            snprintf(serverPath, sizeof(serverPath), "%s/S4%s",
                     "/home/siddhapo", pathname + 3);
            getFileListFromServer(S4_PORT, serverPath, response, &responsePos);

            printf("response: %s\n", response);
            write(client, response, strlen(response));
        }
    }
    close(client);
    printf("S1: Client disconnected\n");
}

int main()
{
    int server, client;
    struct sockaddr_in addr;
    socklen_t addrlen = sizeof(addr);

    server = socket(AF_INET, SOCK_STREAM, 0);
    if (server < 0)
    {
        perror("Socket creation failed");
        exit(1);
    }

    int opt = 1;
    setsockopt(server, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons(PORT);

    if (bind(server, (struct sockaddr *)&addr, sizeof(addr)) < 0)
    {
        perror("Bind failed");
        exit(1);
    }

    if (listen(server, 5) < 0)
    {
        perror("Listen failed");
        exit(1);
    }

    printf("S1 Main Server running on port %d\n", PORT);
    printf("Ready to accept client connections...\n");

    while (1)
    {
        client = accept(server, (struct sockaddr *)&addr, &addrlen);
        if (client < 0)
            continue;

        printf("S1: New client connected\n");

        if (fork() == 0)
        {
            close(server);
            prcclient(client);
            exit(0);
        }
        close(client);
        waitpid(-1, NULL, WNOHANG);
    }

    return 0;
}
