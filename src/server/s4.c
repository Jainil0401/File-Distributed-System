

/*
 * ====================================================================
 *                 DISTRIBUTED FILE SYSTEM - SERVER S4
 *                        (ZIP STORAGE SERVER)
 * ====================================================================
 * Authors: Jainil Patel (110190585)
 * 
 * Description: This is the ZIP storage server (S4) that handles ZIP 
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

#define PORT 5003
#define BUFFER_SIZE 4096

// Creating directories recursively for ZIP files
void createDirectory(char* path) {
    char cmd[512];
    snprintf(cmd, sizeof(cmd), "mkdir -p \"%s\"", path);
    system(cmd);
    printf("S4: Created directory %s\n", path);
}

// Receiving and storing ZIP file from S1
void receiveAndStoreFile(int client) {
    char targetPath[256], fileName[256];
    // Reading null-terminated destination path
    int position = 0;
    while (position < sizeof(targetPath) - 1) {
        if (read(client, &targetPath[position], 1) <= 0) break;
        if (targetPath[position] == '\0') break;
        position++;
    }
    targetPath[position] = '\0';
    
    // Read null-terminated filename
    position = 0;
    while (position < sizeof(fileName) - 1) {
        if (read(client, &fileName[position], 1) <= 0) break;
        if (fileName[position] == '\0') break;
        position++;
    }
    fileName[position] = '\0';

    // Reading file size from client
    long fileSize;
    read(client, &fileSize, sizeof(fileSize));

    printf("S4: Storing ZIP file %s in %s\n", fileName, targetPath);
    createDirectory(targetPath);

    // Constructing full file path
    char fullPath[512];
    snprintf(fullPath, sizeof(fullPath), "%s/%s", targetPath, fileName);
    
    // Opening file for writing
    FILE* fileHandle = fopen(fullPath, "wb");
    if (!fileHandle) {
        printf("S4: Cannot create file %s\n", fullPath);
        return;
    }

    // Receiving file data in chunks
    char dataBuffer[BUFFER_SIZE];
    long totalReceived = 0;
    while (totalReceived < fileSize) {
        // Reading data chunk from client
        int bytesReceived = read(client, dataBuffer, BUFFER_SIZE);
        if (bytesReceived > 0) {
            // Writing data to file
            fwrite(dataBuffer, 1, bytesReceived, fileHandle);
            totalReceived += bytesReceived;
        }
    }
    // Closing file and reporting success
    fclose(fileHandle);
    printf("S4: Successfully stored %s (%ld bytes)\n", fileName, fileSize);
}

// Transmitting ZIP file to S1 for client download
void sendFile(int client, char* filepath) {
    // Opening file for reading
    FILE* fileHandle = fopen(filepath, "rb");
    if (!fileHandle) {
        // Sending zero size for file not found
        long fileSize = 0;
        write(client, &fileSize, sizeof(fileSize));
        printf("S4: File not found: %s\n", filepath);
        return;
    }

    // Calculating file size
    fseek(fileHandle, 0, SEEK_END);
    long fileSize = ftell(fileHandle);
    fseek(fileHandle, 0, SEEK_SET);
    // Sending file size to client
    write(client, &fileSize, sizeof(fileSize));

    // Sending file content in chunks
    char dataBuffer[BUFFER_SIZE];
    while (!feof(fileHandle)) {
        int bytesRead = fread(dataBuffer, 1, BUFFER_SIZE, fileHandle);
        if (bytesRead > 0) {
            write(client, dataBuffer, bytesRead);
        }
    }
    // Closing file and reporting success
    fclose(fileHandle);
    printf("S4: Sent ZIP file %s (%ld bytes)\n", filepath, fileSize);
}

// Deleting ZIP file from storage
void deleteFile(char* filepath) {
    // Attempting to delete file
    if (unlink(filepath) == 0) {
        printf("S4: Deleted ZIP file: %s\n", filepath);
    } else {
        printf("S4: Failed to delete: %s\n", filepath);
    }
}

// Create tar file of all ZIP files
void createTarFile(int client) {
    char cmd[512];
    snprintf(cmd, sizeof(cmd), "cd %s/S4 && find . -name '*.zip' -print0 | tar --null -cf zip.tar --files-from=-", 
            getenv("HOME") ? getenv("HOME") : ".");
    system(cmd);

    char tarpath[512];
    snprintf(tarpath, sizeof(tarpath), "%s/S4/zip.tar", 
            getenv("HOME") ? getenv("HOME") : ".");
    
    FILE* file = fopen(tarpath, "rb");
    if (!file) {
        long size = 0;
        write(client, &size, sizeof(size));
        printf("S4: No ZIP files found for tar\n");
        return;
    }

    fseek(file, 0, SEEK_END);
    long size = ftell(file);
    fseek(file, 0, SEEK_SET);
    write(client, &size, sizeof(size));

    char buffer[BUFFER_SIZE];
    while (!feof(file)) {
        int bytes = fread(buffer, 1, BUFFER_SIZE, file);
        if (bytes > 0) {
            write(client, buffer, bytes);
        }
    }
    fclose(file);
    unlink(tarpath);
    printf("S4: Sent zip.tar (%ld bytes)\n", size);
}

// Listing ZIP files in directory
void listFiles(int client, char* dirPath) {
    // Opening directory for reading
    DIR* directory = opendir(dirPath);
    char responseBuffer[BUFFER_SIZE] = "";
    
    if (directory) {
        struct dirent* dirEntry;
        // Reading directory entries
        while ((dirEntry = readdir(directory))) {
            // Skipping hidden files
            if (dirEntry->d_name[0] != '.') {
                // Checking file extension
                char* fileExtension = strrchr(dirEntry->d_name, '.');
                if (fileExtension && strcmp(fileExtension, ".zip") == 0) {
                    // Adding ZIP file to response
                    strcat(responseBuffer, dirEntry->d_name);
                    strcat(responseBuffer, "\n");
                }
            }
        }
        closedir(directory);
    }
    
    write(client, responseBuffer, strlen(responseBuffer));
    printf("S4: Listed ZIP files in: %s\n", dirPath);
}

int main() {
    int server, client;
    struct sockaddr_in addr;
    socklen_t addrlen = sizeof(addr);

    // Creating server socket
    server = socket(AF_INET, SOCK_STREAM, 0);
    if (server < 0) {
        perror("Socket creation failed");
        exit(1);
    }

    // Setting socket options for reuse
    int opt = 1;
    setsockopt(server, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    // Configuring server address
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons(PORT);

    // Binding socket to port
    if (bind(server, (struct sockaddr*)&addr, sizeof(addr)) < 0) {
        perror("Bind failed");
        exit(1);
    }

    if (listen(server, 5) < 0) {
        perror("Listen failed");
        exit(1);
    }

    printf("S4 ZIP Server running on port %d\n", PORT);

    while (1) {
        client = accept(server, (struct sockaddr*)&addr, &addrlen);
        if (client < 0) continue;

        printf("S4: S1 server connected\n");

        char command[10];
        read(client, command, sizeof(command));

        if (strncmp(command, "STORE", 5) == 0) {
            receiveAndStoreFile(client);
            
        } else if (strncmp(command, "GET", 3) == 0) {
            char filepath[256];
            printf("S4: DEBUG - Received GET command\n");
            
            // Add small delay to ensure command is fully processed
            usleep(50000); // 0.05 second delay
            
            // Read null-terminated filepath with better error handling
            int pos = 0;
            int consecutive_nulls = 0;
            
            while (pos < sizeof(filepath) - 1) {
                int bytes_read = read(client, &filepath[pos], 1);
                if (bytes_read <= 0) {
                    printf("S4: DEBUG - Read error or connection closed while reading path\n");
                    break;
                }
                
                if (filepath[pos] == '\0') {
                    consecutive_nulls++;
                    if (consecutive_nulls >= 1) break; // Stop at first null terminator
                } else {
                    consecutive_nulls = 0;
                }
                pos++;
            }
            filepath[pos] = '\0';
            
            printf("S4: DEBUG - Received GET request for path: '%s' (length: %d)\n", filepath, pos);
            
            // Add delay before processing the file request
            usleep(50000); // 0.05 second delay
            
            sendFile(client, filepath);
            
        } else if (strncmp(command, "DELETE", 6) == 0) {
            char filepath[256];
            // Read null-terminated filepath
            int pos = 0;
            while (pos < sizeof(filepath) - 1) {
                if (read(client, &filepath[pos], 1) <= 0) break;
                if (filepath[pos] == '\0') break;
                pos++;
            }
            filepath[pos] = '\0';
            deleteFile(filepath);
            
        } else if (strncmp(command, "TAR", 3) == 0) {
            char type[10];
            // Read null-terminated type
            int pos = 0;
            while (pos < sizeof(type) - 1) {
                if (read(client, &type[pos], 1) <= 0) break;
                if (type[pos] == '\0') break;
                pos++;
            }
            type[pos] = '\0';
            createTarFile(client);
            
        } else if (strncmp(command, "LIST", 4) == 0) {
            char dirPath[256];
            // Read null-terminated directory path
            int pos = 0;
            usleep(50000); // 0.05 second delay
            while (pos < sizeof(dirPath) - 1) {
                if (read(client, &dirPath[pos], 1) <= 0) break;
                if (dirPath[pos] == '\0') break;
                pos++;
            }
            dirPath[pos] = '\0';

            listFiles(client, dirPath);
            
        } else {
            printf("S4: Unknown command: %s\n", command);
        }

        close(client);
    }

    return 0;
}
