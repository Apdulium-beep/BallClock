package local.ballclock.controller;

final class ApPasswordPolicy {
    static boolean valid(String value){
        if(value==null)return false;
        if(value.isEmpty())return true;
        if(value.length()<8||value.length()>63)return false;
        for(int i=0;i<value.length();++i)if(value.charAt(i)<32||value.charAt(i)>126)return false;
        return true;
    }
    static String quote(String value){return "\""+value.replace("\\","\\\\").replace("\"","\\\"")+"\"";}
}
