

/*
 * ====================================================================
 *                 DISTRIBUTED FILE SYSTEM - SERVER S3
 *                        (TXT STORAGE SERVER)
 * ====================================================================
 * Authors: Jainil Patel (110190585)
 * 
 * Description: This is the TXT storage server (S3) that handles text 
 *              file storage, retrieval, and management operations 
 *              within the distributed file system.
 * ====================================================================
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>
#include <dirent.h>
#include <sys/stat.h>

#define PORT 5002
#define BUFFER_SIZE 4096

// Creating directories recursively for TXT files
void createDirectory(char *path)
{
    char cmd[512];
    snprintf(cmd, sizeof(cmd), "mkdir -p \"%s\"", path);
    system(cmd);
    printf("S3: Created directory %s\n", path);
}

// Receiving and storing TXT file from S1
void receiveAndStoreFile(int client)
{
    char targetPath[256], fileName[256];
    // Reading null-terminated destination path
    int position = 0;
    while (position < sizeof(targetPath) - 1)
    {
        if (read(client, &targetPath[position], 1) <= 0)
            break;
        if (targetPath[position] == '\0')
            break;
        position++;
    }
    targetPath[position] = '\0';

    // Read null-terminated filename
    position = 0;
    while (position < sizeof(fileName) - 1)
    {
        if (read(client, &fileName[position], 1) <= 0)
            break;
        if (fileName[position] == '\0')
            break;
        position++;
    }
    fileName[position] = '\0';

    // Reading file size from client
    long fileSize;
    read(client, &fileSize, sizeof(fileSize));

    printf("S3: Storing TXT file %s in %s\n", fileName, targetPath);
    createDirectory(targetPath);

    // Constructing full file path
    char fullPath[512];
    snprintf(fullPath, sizeof(fullPath), "%s/%s", targetPath, fileName);

    // Opening file for writing
    FILE *fileHandle = fopen(fullPath, "wb");
    if (!fileHandle)
    {
        printf("S3: Cannot create file %s\n", fullPath);
        return;
    }

    char dataBuffer[BUFFER_SIZE];
    long totalReceived = 0;
    while (totalReceived < fileSize)
    {
        int bytesReceived = read(client, dataBuffer, BUFFER_SIZE);
        if (bytesReceived > 0)
        {
            fwrite(dataBuffer, 1, bytesReceived, fileHandle);
            totalReceived += bytesReceived;
        }
    }
    fclose(fileHandle);
    printf("S3: Successfully stored %s (%ld bytes)\n", fileName, fileSize);
}

// Send file to S1 (for client download)
void sendFile(int client, char *filepath)
{
    FILE *fileHandle = fopen(filepath, "rb");
    if (!fileHandle)
    {
        long fileSize = 0;
        write(client, &fileSize, sizeof(fileSize));
        printf("S3: File not found: %s\n", filepath);
        return;
    }

    fseek(fileHandle, 0, SEEK_END);
    long fileSize = ftell(fileHandle);
    printf("S3: Sending file %s (%ld bytes)\n", filepath, fileSize);
    fseek(fileHandle, 0, SEEK_SET);
    write(client, &fileSize, sizeof(fileSize));

    char dataBuffer[BUFFER_SIZE];
    while (!feof(fileHandle))
    {
        int bytesRead = fread(dataBuffer, 1, BUFFER_SIZE, fileHandle);
        if (bytesRead > 0)
        {
            write(client, dataBuffer, bytesRead);
        }
    }
    fclose(fileHandle);
    printf("S3: Sent TXT file %s (%ld bytes)\n", filepath, size);
}

// Delete file
void deleteFile(char *filepath)
{
    if (unlink(filepath) == 0)
    {
        printf("S3: Deleted TXT file: %s\n", filepath);
    }
    else
    {
        printf("S3: Failed to delete: %s\n", filepath);
    }
}

// Create tar file of all TXT files
void createTarFile(int client)
{
    char cmd[512];
    snprintf(cmd, sizeof(cmd), "cd %s/S3 && find . -name '*.txt' -print0 | tar --null -cf text.tar --files-from=-",
             getenv("HOME") ? getenv("HOME") : ".");
    system(cmd);

    char tarpath[512];
    snprintf(tarpath, sizeof(tarpath), "%s/S3/text.tar",
             getenv("HOME") ? getenv("HOME") : ".");

    FILE *file = fopen(tarpath, "rb");
    if (!file)
    {
        long size = 0;
        write(client, &size, sizeof(size));
        printf("S3: No TXT files found for tar\n");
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
    unlink(tarpath);
    printf("S3: Sent text.tar (%ld bytes)\n", size);
}

// List TXT files in directory
void listFiles(int client, char *dirPath)
{
    printf("S3: Listing TXT files in directory: %s\n", dirPath);
    DIR *directory = opendir(dirPath);
    char responseBuffer[BUFFER_SIZE] = "";

    if (directory)
    {
        struct dirent *dirEntry;
        while ((dirEntry = readdir(directory)))
        {
            if (dirEntry->d_name[0] != '.')
            {
                char *fileExtension = strrchr(dirEntry->d_name, '.');
                if (fileExtension && strcmp(fileExtension, ".txt") == 0)
                {
                    strcat(responseBuffer, dirEntry->d_name);
                    strcat(responseBuffer, "\n");
                }
            }
        }
        closedir(directory);
    }

    write(client, responseBuffer, strlen(responseBuffer));
    printf("response: %s\n", responseBuffer);
    printf("S3: Listed TXT files in: %s\n", dirPath);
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

    printf("S3 TXT Server running on port %d\n", PORT);

    while (1)
    {
        client = accept(server, (struct sockaddr *)&addr, &addrlen);
        if (client < 0)
            continue;

        printf("S3: S1 server connected\n");

        char command[10];
        read(client, command, sizeof(command));

        if (strncmp(command, "STORE", 5) == 0)
        {
            receiveAndStoreFile(client);
        }
        else if (strncmp(command, "GET", 3) == 0)
        {
            char filepath[256];
            printf("S3: DEBUG - Received GET command\n");

            // Add small delay to ensure command is fully processed
            usleep(50000); // 0.05 second delay

            // Read null-terminated filepath with better error handling
            int pos = 0;
            int consecutive_nulls = 0;

            while (pos < sizeof(filepath) - 1)
            {
                int bytes_read = read(client, &filepath[pos], 1);
                if (bytes_read <= 0)
                {
                    printf("S3: DEBUG - Read error or connection closed while reading path\n");
                    break;
                }

                if (filepath[pos] == '\0')
                {
                    consecutive_nulls++;
                    if (consecutive_nulls >= 1)
                        break; // Stop at first null terminator
                }
                else
                {
                    consecutive_nulls = 0;
                }
                pos++;
            }
            filepath[pos] = '\0';

            printf("S3: DEBUG - Received GET request for path: '%s' (length: %d)\n", filepath, pos);
            printf("S3: GET command received for file: %s\n", filepath);

            // Add delay before processing the file request
            usleep(50000); // 0.05 second delay

            sendFile(client, filepath);
        }
        else if (strncmp(command, "DELETE", 6) == 0)
        {
            char filepath[256];
            // Read null-terminated filepath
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
            deleteFile(filepath);
        }
        else if (strncmp(command, "TAR", 3) == 0)
        {
            char type[10];
            // Read null-terminated type
            int pos = 0;
            printf("S3: DEBUG : %s\n", command);

            while (pos < sizeof(type) - 1)
            {
                if (read(client, &type[pos], 1) <= 0)
                    break;
                if (type[pos] == '\0')
                    break;
                pos++;
            }
            printf("S3: DEBUG - Received TAR request for type: %s\n", type);
            type[pos] = '\0';
            createTarFile(client);
        }
        else if (strncmp(command, "LIST", 4) == 0)
        {
            char dirPath[256];
            // Read null-terminated directory path
            int pos = 0;
            while (pos < sizeof(dirPath) - 1)
            {
                if (read(client, &dirPath[pos], 1) <= 0)
                    break;
                if (dirPath[pos] == '\0')
                    break;
                pos++;
            }
            dirPath[pos] = '\0';
            listFiles(client, dirPath);
        }
        else
        {
            printf("S3: Unknown command: %s\n", command);
        }

        close(client);
    }

    return 0;
}
