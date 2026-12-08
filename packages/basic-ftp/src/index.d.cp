// Type definitions for CP

import { FileType, UnixPermission, UnixPermissions, FtpDateTime, FileInfo } from "./file_info.cp";
import { FtpErrorKind, FTPResponse, FTPError, ParsedResponse, isSingleLine, isMultiline, positivePreliminary, positiveCompletion, positiveIntermediate, parseResponseCode, parseControlResponse } from "./control.cp";
import { PasvEndpoint, SocketAddressInfo, describeAddress, describeTLS, isLoopback, ipIsPrivateV4Address, isSafePathName, parseEpsvResponse, parsePasvResponse, normalizeIpHost, hostsMatch, joinRemotePath } from "./net_utils.cp";
import { ListingFormat, parseMLSxDate, testLineMLSD, parseLineMLSD, testLineDOS, parseLineDOS, testLineUnix, parseLineUnix, ParsedList, detectListingFormat, parseList } from "./parse_list.cp";
import { ProgressType, ProgressInfo, ProgressCallback, ProgressTracker, StringWriter, TransferWatchdog } from "./progress.cp";
import { StringEncoding, IpFamily, MockFtpTransport, FTPContext } from "./context.cp";
import { SecureMode, UploadCommand, AccessOptions, ClientOptions, UploadOptions, TransferStrategy, enterPassiveModeIPv6, enterPassiveModeIPv4, enterPassiveModeIPv4ForceControlHostIP, Client } from "./client.cp";
