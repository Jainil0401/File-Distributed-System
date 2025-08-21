/*
 * ====================================================================
 *                    DISTRIBUTED FILE SYSTEM CLIENT
 * ====================================================================
 * Authors: Jainil Patel (110190585)
 * 
 * Description: This is a simple client program for interacting with 
 *              the S1 server which provides file management operations.
 * ====================================================================
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <sys/stat.h>
#include <fcntl.h>

#define S1_PORT 5000
#define BUFFER_SIZE 4096
#define MAX_FILENAME 256
#define MAX_PATH 512

// Establishing connection to S1 server
int connect_to_server()
{
    int sockfd;
    struct sockaddr_in server_addr;

    // Creating socket for communication
    sockfd = socket(AF_INET, SOCK_STREAM, 0);
    if (sockfd < 0)
    {
        perror("Socket creation failed");
        return -1;
    }

    // Configuring server address structure
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(S1_PORT);
    server_addr.sin_addr.s_addr = inet_addr("127.0.0.1");

    // Connecting to S1 server
    if (connect(sockfd, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0)
    {
        perror("Connection to S1 failed");
        close(sockfd);
        return -1;
    }

    return sockfd;
}

// Sending file to server via socket
int send_file(int sockfd, const char *filename)
{
    // Opening file for reading
    FILE *fileHandle = fopen(filename, "rb");
    if (!fileHandle)
    {
        printf("Error: Cannot open file '%s'\n", filename);
        return -1;
    }

    // Determining file size
    fseek(fileHandle, 0, SEEK_END);
    long fileSize = ftell(fileHandle);
    fseek(fileHandle, 0, SEEK_SET);

    // Transmitting filename
    write(sockfd, filename, strlen(filename) + 1);

    // Transmitting file size
    write(sockfd, &fileSize, sizeof(fileSize));

    // Transmitting file content
    char dataBuffer[BUFFER_SIZE];
    size_t bytesRead;
    long totalTransmitted = 0;

    // Reading and sending data in chunks
    while ((bytesRead = fread(dataBuffer, 1, BUFFER_SIZE, fileHandle)) > 0)
    {
        if (write(sockfd, dataBuffer, bytesRead) != bytesRead)
        {
            printf("Error sending file data\n");
            fclose(fileHandle);
            return -1;
        }
        // Tracking total bytes transmitted
        totalTransmitted += bytesRead;
    }

    // Closing file and reporting success
    fclose(fileHandle);
    printf("File '%s' sent successfully (%ld bytes)\n", filename, totalTransmitted);
    return 0;
}

// Receiving file from server via socket
int receive_file(int sockfd, const char *filename)
{
    long fileSize;

    // Retrieving file size from server
    if (read(sockfd, &fileSize, sizeof(fileSize)) <= 0)
    {
        printf("Error receiving file size for '%s'\n", filename);
        return -1;
    }

    // Validating file size
    if (fileSize <= 0)
    {
        printf("File '%s' not found or empty\n", filename);
        return -1;
    }

    // Creating/opening file for writing
    FILE *fileHandle = fopen(filename, "wb");
    if (!fileHandle)
    {
        printf("Error creating file '%s'\n", filename);
        return -1;
    }

    // Retrieving file content in chunks
    char dataBuffer[BUFFER_SIZE];
    long totalDownloaded = 0;
    int bytesReceived;

    // Downloading file content in chunks
    while (totalDownloaded < fileSize)
    {
        // Calculating optimal chunk size
        int chunkSize = (fileSize - totalDownloaded > BUFFER_SIZE) ? BUFFER_SIZE : (fileSize - totalDownloaded);

        // Reading data chunk from server
        bytesReceived = read(sockfd, dataBuffer, chunkSize);
        if (bytesReceived <= 0)
        {
            printf("Error receiving file data\n");
            fclose(fileHandle);
            unlink(filename);
            return -1;
        }

        // Writing data to local file
        fwrite(dataBuffer, 1, bytesReceived, fileHandle);
        totalDownloaded += bytesReceived;
    }

    // Closing file and reporting success
    fclose(fileHandle);
    printf("File '%s' downloaded successfully (%ld bytes)\n", filename, totalDownloaded);
    return 0;
}

// Uploading files to distributed file system
int cmd_uploadf(int argc, char **argv)
{
    // Validating argument count
    if (argc < 3 || argc > 5)
    {
        printf("Usage: uploadf filename1 [filename2] [filename3] destination_path\n");
        return -1;
    }

    // Validating destination path format
    char *dest_path = argv[argc - 1];
    if (strncmp(dest_path, "~S1/", 4) != 0)
    {
        printf("Error: Destination path must start with ~S1/\n");
        return -1;
    }

    // Checking if files exist before connecting
    int num_files = argc - 2;
    for (int i = 1; i < argc - 1; i++)
    {
        FILE *test = fopen(argv[i], "rb");
        if (!test)
        {
            printf("Error: File '%s' not found\n", argv[i]);
            return -1;
        }
        fclose(test);
        printf(" File '%s' found\n", argv[i]);
    }

    printf("Connecting to S1 server...\n");

    // Establishing connection to server
    int sockfd = connect_to_server();
    if (sockfd < 0)
    {
        printf("Failed to connect to S1 server\n");
        return -1;
    }

    printf(" Connected to S1 server\n");

    // Send command
    char command[] = "uploadf";
    if (write(sockfd, command, strlen(command) + 1) < 0)
    {
        printf("Error sending command\n");
        close(sockfd);
        return -1;
    }
    printf(" Command sent: %s\n", command);

    // Small delay to ensure command is received
    usleep(100000); // 0.1 second delay

    // Send number of files
    printf("About to send file count: %d\n", num_files);
    fflush(stdout);

    int bytes_sent = write(sockfd, &num_files, sizeof(num_files));
    if (bytes_sent < 0)
    {
        printf("Error sending file count\n");
        close(sockfd);
        return -1;
    }
    printf(" File count sent: %d (sent %d bytes)\n", num_files, bytes_sent);
    fflush(stdout);

    // Small delay to ensure file count is received
    usleep(100000); // 0.1 second delay
    // Small delay to ensure file count is received
    usleep(100000); // 0.1 second delay

    // Send destination path
    printf("About to send destination path: %s\n", dest_path);
    fflush(stdout);

    int path_bytes_sent = write(sockfd, dest_path, strlen(dest_path) + 1);
    if (path_bytes_sent < 0)
    {
        printf("Error sending destination path\n");
        close(sockfd);
        return -1;
    }
    printf(" Destination path sent: %s (sent %d bytes)\n", dest_path, path_bytes_sent);
    fflush(stdout);

    // Send each file
    for (int i = 1; i < argc - 1; i++)
    {
        printf("Sending file: %s\n", argv[i]);
        if (send_file(sockfd, argv[i]) < 0)
        {
            printf("Failed to send file: %s\n", argv[i]);
            close(sockfd);
            return -1;
        }
        printf(" File sent: %s\n", argv[i]);
    }

    // Get response
    char response[BUFFER_SIZE];
    int bytes = read(sockfd, response, sizeof(response) - 1);
    if (bytes > 0)
    {
        response[bytes] = '\0';
        printf("Server response: %s\n", response);
    }
    else
    {
        printf("No response from server\n");
    }

    close(sockfd);
    return 0;
}

// Downloading files from distributed file system
int cmd_downlf(int argc, char **argv)
{
    // Validating argument count
    if (argc < 2 || argc > 3)
    {
        printf("Usage: downlf ~S1/path/filename1 [~S1/path/filename2]\n");
        return -1;
    }

    // Validating file paths format
    for (int i = 1; i < argc; i++)
    {
        if (strncmp(argv[i], "~S1/", 4) != 0)
        {
            printf("Error: File path must start with ~S1/\n");
            return -1;
        }
    }

    // Connecting to server
    int sockfd = connect_to_server();
    if (sockfd < 0)
        return -1;

    // Send command
    char command[] = "downlf";
    write(sockfd, command, strlen(command) + 1);

    // Small delay to ensure command is received
    usleep(100000); // 0.1 second delay

    // Send number of files
    int num_files = argc - 1;
    printf("About to send file count: %d\n", num_files);
    write(sockfd, &num_files, sizeof(num_files));

    // Small delay to ensure file count is received
    usleep(100000); // 0.1 second delay

    // For each file to download
    for (int i = 1; i < argc; i++)
    {
        // Send file path to server
        write(sockfd, argv[i], strlen(argv[i]) + 1);

        // Extract filename from path for local save
        char *filename = strrchr(argv[i], '/');
        if (filename)
            filename++;
        else
            filename = argv[i];

        // Receive the file
        if (receive_file(sockfd, filename) < 0)
        {
            close(sockfd);
            return -1;
        }
    }

    close(sockfd);
    return 0;
}

// Removing files from distributed file system
int cmd_removef(int argc, char **argv)
{
    // Validating argument count
    if (argc < 2 || argc > 3)
    {
        printf("Usage: removef ~S1/path/filename1 [~S1/path/filename2]\n");
        return -1;
    }

    // Validating file paths format
    for (int i = 1; i < argc; i++)
    {
        if (strncmp(argv[i], "~S1/", 4) != 0)
        {
            printf("Error: File path must start with ~S1/\n");
            return -1;
        }
    }

    // Connecting to server
    int sockfd = connect_to_server();
    if (sockfd < 0)
        return -1;

    // Sending removef command
    char command[] = "removef";
    write(sockfd, command, strlen(command) + 1);

    // Small delay to ensure command is received
    usleep(100000); // 0.1 second delay

    // Send number of files
    int num_files = argc - 1;
    write(sockfd, &num_files, sizeof(num_files));

    // Small delay to ensure file count is received
    usleep(100000); // 0.1 second delay

    // Send each file path
    for (int i = 1; i < argc; i++)
    {
        write(sockfd, argv[i], strlen(argv[i]) + 1);
    }

    // Get response
    char response[BUFFER_SIZE];
    read(sockfd, response, sizeof(response));
    printf("Server response: %s\n", response);

    close(sockfd);
    return 0;
}

// Downloading tar archive of specific file type
int cmd_downltar(int argc, char **argv)
{
    // Validating argument count
    if (argc != 2)
    {
        printf("Usage: downltar .c|.pdf|.txt\n");
        return -1;
    }

    // Validating file extension
    char *ext = argv[1];
    if (strcmp(ext, ".c") != 0 && strcmp(ext, ".pdf") != 0 && strcmp(ext, ".txt") != 0)
    {
        printf("Error: Extension must be .c, .pdf, or .txt\n");
        return -1;
    }

    // Connecting to server
    int sockfd = connect_to_server();
    if (sockfd < 0)
        return -1;

    // Sending downltar command
    char command[] = "downltar";
    write(sockfd, command, strlen(command) + 1);

    // Small delay to ensure command is received
    usleep(100000); // 0.1 second delay

    // Send extension
    write(sockfd, ext, strlen(ext) + 1);

    // Determine output filename
    char tar_filename[MAX_FILENAME];
    if (strcmp(ext, ".c") == 0)
    {
        strcpy(tar_filename, "cfiles.tar");
    }
    else if (strcmp(ext, ".pdf") == 0)
    {
        strcpy(tar_filename, "pdf.tar");
    }
    else
    {
        strcpy(tar_filename, "text.tar");
    }

    // Receive the tar file
    if (receive_file(sockfd, tar_filename) < 0)
    {
        close(sockfd);
        return -1;
    }

    close(sockfd);
    return 0;
}

// Displaying files in directory across all servers
int cmd_dispfnames(int argc, char **argv)
{
    // Validating argument count
    if (argc != 2)
    {
        printf("Usage: dispfnames ~S1/path\n");
        return -1;
    }

    // Validating path format
    if (strncmp(argv[1], "~S1/", 4) != 0)
    {
        printf("Error: Path must start with ~S1/\n");
        return -1;
    }

    // Connecting to server
    int sockfd = connect_to_server();
    if (sockfd < 0)
        return -1;

    // Sending dispfnames command
    char command[] = "dispfnames";
    write(sockfd, command, strlen(command) + 1);

    // Small delay to ensure command is received
    usleep(100000); // 0.1 second delay

    // Send directory path
    write(sockfd, argv[1], strlen(argv[1]) + 1);

    // Receive and display file list
    char response[BUFFER_SIZE * 4]; // Larger buffer for file listings
    int bytes_received = read(sockfd, response, sizeof(response) - 1);
    if (bytes_received > 0)
    {
        response[bytes_received] = '\0';
        printf("Files in directory %s:\n", argv[1]);
        printf("%s\n", response);
    }
    else
    {
        printf("No files found or error retrieving file list\n");
    }

    close(sockfd);
    return 0;
}

// Displaying usage information for all commands
void print_help()
{
    printf("\nDistributed File System Client - Available Commands:\n");
    printf("====================================================\n\n");
    printf("1. uploadf filename1 [filename2] [filename3] destination_path\n");
    printf("   - Upload 1-3 files to the distributed system\n");
    printf("   - Files are automatically distributed based on extensions\n");
    printf("   - Example: uploadf file1.c file2.txt ~S1/project\n\n");

    printf("2. downlf ~S1/path/filename1 [~S1/path/filename2]\n");
    printf("   - Download 1-2 files from the distributed system\n");
    printf("   - Example: downlf ~S1/project/file1.c ~S1/docs/file2.pdf\n\n");

    printf("3. removef ~S1/path/filename1 [~S1/path/filename2]\n");
    printf("   - Remove 1-2 files from the distributed system\n");
    printf("   - Example: removef ~S1/project/file1.c\n\n");

    printf("4. downltar .c|.pdf|.txt\n");
    printf("   - Download tar archive of all files of specified type\n");
    printf("   - Example: downltar .c (downloads cfiles.tar)\n\n");

    printf("5. dispfnames ~S1/path\n");
    printf("   - Display all files in specified directory\n");
    printf("   - Example: dispfnames ~S1/project\n\n");

    printf("6. help - Display this help message\n");
    printf("7. quit - Exit the client\n\n");
}

// Main client loop - processing user commands
int main()
{
    char input[BUFFER_SIZE];
    char *argv[10];
    int argc;

    printf("Distributed File System Client\n");
    printf("Type 'help' for available commands or 'quit' to exit\n\n");

    while (1)
    {
        printf("s25client$ ");
        fflush(stdout);

        // Reading user input
        if (!fgets(input, sizeof(input), stdin))
        {
            break;
        }

        // Removing newline character
        input[strcspn(input, "\n")] = 0;

        // Skipping empty input
        if (strlen(input) == 0)
        {
            continue;
        }

        // Parsing command into argv
        argc = 0;
        char *token = strtok(input, " ");
        while (token && argc < 10)
        {
            argv[argc++] = token;
            token = strtok(NULL, " ");
        }

        if (argc == 0)
            continue;

        // Processing commands
        if (strcmp(argv[0], "quit") == 0 || strcmp(argv[0], "exit") == 0)
        {
            printf("Goodbye!\n");
            break;
        }
        else if (strcmp(argv[0], "help") == 0)
        {
            print_help();
        }
        else if (strcmp(argv[0], "uploadf") == 0)
        {
            cmd_uploadf(argc, argv);
        }
        else if (strcmp(argv[0], "downlf") == 0)
        {
            cmd_downlf(argc, argv);
        }
        else if (strcmp(argv[0], "removef") == 0)
        {
            cmd_removef(argc, argv);
        }
        else if (strcmp(argv[0], "downltar") == 0)
        {
            cmd_downltar(argc, argv);
        }
        else if (strcmp(argv[0], "dispfnames") == 0)
        {
            cmd_dispfnames(argc, argv);
        }
        else
        {
            printf("Unknown command: %s\n", argv[0]);
            printf("Type 'help' for available commands\n");
        }

        printf("\n");
    }

    return 0;
}